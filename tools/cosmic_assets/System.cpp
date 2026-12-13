#include "tools/cosmic_assets/System.h"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <system_error>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dpapi.h>
#include <shellapi.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <termios.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace cosmic::assets_tool {

namespace {

std::string trimLine(std::string s) {
    while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ' || s.back() == '\t')) s.pop_back();
    size_t a = 0;
    while (a < s.size() && (s[a] == ' ' || s[a] == '\t')) ++a;
    return s.substr(a);
}

#ifdef _WIN32
std::string narrow(const std::wstring& w) {
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), out.data(), n, nullptr, nullptr);
    return out;
}

std::wstring widen(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), n);
    return out;
}

std::string lastError() {
    const DWORD code = GetLastError();
    wchar_t* buf = nullptr;
    FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, code, 0,
                   reinterpret_cast<wchar_t*>(&buf), 0, nullptr);
    std::string msg = buf ? trimLine(narrow(buf)) : std::string();
    if (buf) LocalFree(buf);
    return msg.empty() ? "erreur " + std::to_string(code) : msg;
}
#endif

/// Writes `bytes` to `file` through a temporary file renamed over it (never half a key file).
bool writeReplacing(const fs::path& file, const std::string& bytes, std::string* error) {
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
#ifndef _WIN32
    // Our own folder only (never a folder above it): readable and listed by its owner only.
    ::chmod(file.parent_path().c_str(), 0700);
#endif
    const fs::path tmp = fs::path(file).concat(".tmp");
#ifdef _WIN32
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) {
            if (error) *error = utf8Of(tmp) + " : " + std::strerror(errno);
            return false;
        }
        out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        out.close();
        if (!out) {
            if (error) *error = utf8Of(tmp);
            fs::remove(tmp, ec);
            return false;
        }
    }
#else
    ::unlink(tmp.c_str());
    const int fd = ::open(tmp.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_TRUNC | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (fd < 0) {
        if (error) *error = tmp.string() + " : " + std::strerror(errno);
        return false;
    }
    bool ok = ::fchmod(fd, 0600) == 0;  // whatever the umask
    size_t done = 0;
    while (ok && done < bytes.size()) {
        const ssize_t n = ::write(fd, bytes.data() + done, bytes.size() - done);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) ok = false;
        else done += static_cast<size_t>(n);
    }
    if (ok) ok = ::fsync(fd) == 0;
    const int saved = errno;
    ::close(fd);
    if (!ok) {
        if (error) *error = tmp.string() + " : " + std::strerror(saved);
        ::unlink(tmp.c_str());
        return false;
    }
#endif
    fs::rename(tmp, file, ec);
    if (ec) {
        if (error) *error = utf8Of(file) + " : " + ec.message();
        fs::remove(tmp, ec);
        return false;
    }
    return true;
}

}  // namespace

fs::path pathOf(const std::string& utf8) {
#ifdef _WIN32
    return fs::path(widen(utf8));
#else
    return fs::path(utf8);
#endif
}

std::string utf8Of(const fs::path& p) {
#ifdef _WIN32
    return narrow(p.wstring());
#else
    return p.string();
#endif
}

std::string envValue(const char* name) {
#ifdef _WIN32
    const std::wstring w = widen(name);
    const DWORD n = GetEnvironmentVariableW(w.c_str(), nullptr, 0);
    if (n == 0) return {};
    std::wstring buf(n, L'\0');
    const DWORD got = GetEnvironmentVariableW(w.c_str(), buf.data(), n);
    buf.resize(got);
    return narrow(buf);
#else
    const char* v = std::getenv(name);
    return v ? std::string(v) : std::string();
#endif
}

fs::path keyFilePath() {
#ifdef _WIN32
    const std::string appData = envValue("APPDATA");
    if (appData.empty()) return {};
    return pathOf(appData) / "CosmicPlatformer" / "cosmic-assets.key";
#else
    const std::string xdg = envValue("XDG_CONFIG_HOME");
    if (!xdg.empty() && xdg[0] == '/') return fs::path(xdg) / "cosmic-platformer" / "cosmic-assets.key";
    const std::string home = envValue("HOME");
    if (home.empty()) return {};
    return fs::path(home) / ".config" / "cosmic-platformer" / "cosmic-assets.key";
#endif
}

bool keyFileEncrypted() {
#ifdef _WIN32
    return true;
#else
    return false;
#endif
}

bool saveKey(const fs::path& file, const SavedKey& key, std::string* error) {
    const std::string text = encodeKeyFile(key);
#ifdef _WIN32
    // DPAPI: encrypted for this Windows account (another account, or the file copied to another computer, cannot read it).
    DATA_BLOB in{static_cast<DWORD>(text.size()), reinterpret_cast<BYTE*>(const_cast<char*>(text.data()))};
    DATA_BLOB out{};
    if (!CryptProtectData(&in, L"cosmic-assets", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) {
        if (error) *error = lastError();
        return false;
    }
    std::string blob(reinterpret_cast<const char*>(out.pbData), out.cbData);
    SecureZeroMemory(out.pbData, out.cbData);
    LocalFree(out.pbData);
    return writeReplacing(file, blob, error);
#else
    return writeReplacing(file, text, error);
#endif
}

KeyLoad loadKey(const fs::path& file, SavedKey& out, std::string* error) {
    std::error_code ec;
    if (file.empty() || !fs::exists(file, ec)) return KeyLoad::Missing;
    std::string bytes;
    bool tooBig = false;
    if (!readFileBytes(file, 64 * 1024, bytes, &tooBig)) {
        if (error) *error = utf8Of(file);
        return KeyLoad::Unreadable;
    }
#ifdef _WIN32
    DATA_BLOB in{static_cast<DWORD>(bytes.size()), reinterpret_cast<BYTE*>(bytes.data())};
    DATA_BLOB plain{};
    if (!CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &plain)) {
        if (error) *error = lastError();
        return KeyLoad::Unreadable;
    }
    std::string text(reinterpret_cast<const char*>(plain.pbData), plain.cbData);
    SecureZeroMemory(plain.pbData, plain.cbData);
    LocalFree(plain.pbData);
#else
    const std::string& text = bytes;
#endif
    auto key = decodeKeyFile(text);
    if (!key) {
        if (error) *error = utf8Of(file);
        return KeyLoad::Unreadable;
    }
    out = *key;
    return KeyLoad::Ok;
}

bool forgetKey(const fs::path& file, bool* existed, std::string* error) {
    std::error_code ec;
    const bool removed = !file.empty() && fs::remove(file, ec);
    if (existed) *existed = removed;
    if (ec) {
        if (error) *error = utf8Of(file) + " : " + ec.message();
        return false;
    }
    return true;
}

std::string readSecret(const std::string& prompt) {
    std::string line;
#ifdef _WIN32
    HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
    DWORD mode = 0;
    const bool console = in != INVALID_HANDLE_VALUE && GetConsoleMode(in, &mode);
    if (console) {
        std::cerr << prompt << std::flush;
        SetConsoleMode(in, (mode & ~static_cast<DWORD>(ENABLE_ECHO_INPUT)) | ENABLE_LINE_INPUT);
        wchar_t buf[512];
        DWORD got = 0;
        std::wstring w;
        if (ReadConsoleW(in, buf, 511, &got, nullptr)) w.assign(buf, got);
        SecureZeroMemory(buf, sizeof buf);
        SetConsoleMode(in, mode);
        std::cerr << "\n";
        line = narrow(w);
    } else {
        std::getline(std::cin, line);
    }
#else
    if (::isatty(STDIN_FILENO)) {
        std::cerr << prompt << std::flush;
        termios old{};
        const bool got = ::tcgetattr(STDIN_FILENO, &old) == 0;
        if (got) {
            termios quiet = old;
            quiet.c_lflag &= ~static_cast<tcflag_t>(ECHO);
            quiet.c_lflag |= ICANON;
            ::tcsetattr(STDIN_FILENO, TCSAFLUSH, &quiet);
        }
        std::getline(std::cin, line);
        if (got) ::tcsetattr(STDIN_FILENO, TCSAFLUSH, &old);
        std::cerr << "\n";
    } else {
        std::getline(std::cin, line);
    }
#endif
    return trimLine(line);
}

std::string readAllInput(size_t max) {
#ifdef _WIN32
    HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
    DWORD mode = 0;
    if (in != INVALID_HANDLE_VALUE && GetConsoleMode(in, &mode)) {
        // Typed in the console: UTF-16, until Ctrl+Z.
        std::wstring w;
        wchar_t buf[1024];
        DWORD got = 0;
        while (w.size() < max && ReadConsoleW(in, buf, 1024, &got, nullptr) && got > 0) {
            std::wstring part(buf, got);
            const size_t z = part.find(L'\x1a');
            w += part.substr(0, z);
            if (z != std::wstring::npos) break;
        }
        return narrow(w).substr(0, max);
    }
#endif
    std::string out;
    char buf[4096];
    while (out.size() < max) {
        std::cin.read(buf, sizeof buf);
        const std::streamsize n = std::cin.gcount();
        if (n <= 0) break;
        out.append(buf, static_cast<size_t>(n));
    }
    if (out.size() > max) out.resize(max);
    return out;
}

Lang systemLanguage(const std::string& forced) {
    Lang fallback = Lang::En;
#ifdef _WIN32
    if (PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_FRENCH) fallback = Lang::Fr;
#endif
    return languageFrom(forced, {envValue("LC_ALL"), envValue("LC_MESSAGES"), envValue("LANG")}, fallback);
}

fs::path programFolder() {
#ifdef _WIN32
    std::wstring buf(32768, L'\0');
    const DWORD n = GetModuleFileNameW(nullptr, buf.data(), static_cast<DWORD>(buf.size()));
    if (n == 0 || n >= buf.size()) return {};
    buf.resize(n);
    return fs::path(buf).parent_path();
#elif defined(__linux__)
    std::error_code ec;
    const fs::path self = fs::read_symlink("/proc/self/exe", ec);
    return ec ? fs::path() : self.parent_path();
#else
    return {};
#endif
}

bool readFileBytes(const fs::path& p, size_t max, std::string& out, bool* tooBig) {
    if (tooBig) *tooBig = false;
    std::error_code ec;
    if (!fs::is_regular_file(p, ec)) return false;
    const auto size = fs::file_size(p, ec);
    if (ec) return false;
    if (size > max) {
        if (tooBig) *tooBig = true;
        return false;
    }
    std::ifstream in(p, std::ios::binary);
    if (!in) return false;
    out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return in.good() || in.eof();
}

void prepareConsole() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
}

std::vector<std::string> commandLine(int argc, char** argv) {
    std::vector<std::string> out;
#ifdef _WIN32
    (void)argv;
    int n = 0;
    LPWSTR* wide = CommandLineToArgvW(GetCommandLineW(), &n);
    if (wide) {
        for (int i = 1; i < n; ++i) out.push_back(narrow(wide[i]));
        LocalFree(wide);
        return out;
    }
#endif
    for (int i = 1; i < argc; ++i) out.emplace_back(argv[i]);
    return out;
}

}  // namespace cosmic::assets_tool
