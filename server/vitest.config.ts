import { cloudflareTest, readD1Migrations } from "@cloudflare/vitest-plugin";
import { execFileSync } from "node:child_process";
import { defineConfig } from "vitest/config";

// Tests run inside the Workers runtime (Miniflare) with a local D1 database and R2 bucket:
// no Cloudflare account and no network are needed.
export default defineConfig(async () => {
    // The site's files carried by the Worker (src/siteFiles.generated.ts) and its English, as before a deploy.
    execFileSync(process.execPath, ["scripts/site-i18n.mjs"], { stdio: "inherit" });
    const migrations = await readD1Migrations("./migrations");
    return {
        plugins: [
            cloudflareTest({
                wrangler: { configPath: "./wrangler.jsonc", environment: "dev" },
                miniflare: {
                    bindings: {
                        TEST_MIGRATIONS: migrations,
                        IP_HASH_SALT: "test-only-salt",
                        ADMIN_TOKEN: "test-admin-token-0123456789abcdef0123456789",
                        EDGE_CACHE_SECONDS: "0",
                        // Real limits in tests (the dev environment multiplies them).
                        RATE_LIMIT_SCALE: "1",
                        // Faster hashing in tests; production uses 100 000 iterations.
                        PBKDF2_ITERATIONS: "10000",
                        // Backups: no wait before the pre_import copy; 1 MiB parts (several per file).
                        BACKUP_SETTLE_MS: "0",
                        BACKUP_IMPORT_PART_SIZE: "1048576",
                        // Gifts: small steps, so that a send of a few hundred players goes on over several requests.
                        GIFT_STEP_PLAYERS: "100",
                        GIFT_STEPS_PER_REQUEST: "2",
                        // Atelier Claude (aiDraw.ts): a key that only the tests' mocked fetch sees, a 1 $ day.
                        ANTHROPIC_API_KEY: "test-claude-key",
                        AI_DAILY_BUDGET_USD: "1",
                    },
                },
            }),
        ],
        // The wiki's tests walk the whole world of L'Outremonde (about 5 000 rooms in 2.244): far past the default 5 s.
        test: { setupFiles: ["./test/setup.ts"], testTimeout: 120_000 },
    };
});
