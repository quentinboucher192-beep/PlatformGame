#pragma once

// cosmic-assets (2.150): what touches the system. The key kept on this computer (Windows: DPAPI, encrypted for the
// Windows account; elsewhere: a file readable by its owner only, 0600, NOT encrypted), the secret read without echo,
// the system's language, the program's folder, UTF-8 in and out of the Windows console.

#include <filesystem>
#include <string>
#include <vector>

#include "tools/cosmic_assets/CosmicAssets.h"

namespace cosmic::assets_tool {

/// Where the key is kept: %APPDATA%\CosmicPlatformer\cosmic-assets.key (Windows),
/// $XDG_CONFIG_HOME/cosmic-platformer/cosmic-assets.key or ~/.config/cosmic-platformer/cosmic-assets.key. Empty when
/// neither variable gives a folder.
std::filesystem::path keyFilePath();

/// Whether the kept key is encrypted (Windows: DPAPI) rather than only protected by the file's permissions.
bool keyFileEncrypted();

/// Writes the key file (replacing it in one step). POSIX: its folder 0700, the file 0600 whatever the umask.
bool saveKey(const std::filesystem::path& file, const SavedKey& key, std::string* error);

enum class KeyLoad { Ok, Missing, Unreadable };
/// Reads the key file.
KeyLoad loadKey(const std::filesystem::path& file, SavedKey& out, std::string* error);

/// Deletes the key file; `existed` false when there was none.
bool forgetKey(const std::filesystem::path& file, bool* existed, std::string* error);

/// Reads one line without showing it when the input is a console (the prompt on the error output); a plain line
/// when it is not (cosmic-assets login < key.txt). The line's end and spaces around it are left out.
std::string readSecret(const std::string& prompt);
/// The whole standard input (comment --text -), `max` bytes at most.
std::string readAllInput(size_t max);

/// The system's language when --lang does not give it: LC_ALL, LC_MESSAGES, LANG, then Windows' own.
Lang systemLanguage(const std::string& forced);

/// The folder of this program (its data/ when it is installed with the game); empty when unknown.
std::filesystem::path programFolder();

/// A path from a UTF-8 text, and back (Windows' paths are UTF-16).
std::filesystem::path pathOf(const std::string& utf8);
std::string utf8Of(const std::filesystem::path& p);

/// A file's bytes, `max` at most (false when it cannot be read or is larger: `tooBig` then true).
bool readFileBytes(const std::filesystem::path& p, size_t max, std::string& out, bool* tooBig);

/// Windows: the console prints UTF-8. Elsewhere nothing.
void prepareConsole();
/// The command line in UTF-8 (Windows: from its UTF-16 command line), without the program's name.
std::vector<std::string> commandLine(int argc, char** argv);

/// An environment variable's value (UTF-8), empty when it is not set.
std::string envValue(const char* name);

}  // namespace cosmic::assets_tool
