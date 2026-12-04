// Types of levelRegistration.mjs (imported by src/admin.ts, scripts/levels-migration.mjs and the tests).

export class LevelRegistrationError extends Error {}

/** An entry of `CosmicPlatformer --online-manifest` (only what the registration reads). */
export interface RegisteredLevel {
    id: string;
    name: string;
    planet_id: string;
    planet_name?: string;
    order: number;
    version: number;
    content_hash: string;
    total_collectibles: number;
    total_enemies: number;
    time_limit_ms: number;
    min_time_ms: number;
    bounds: number[];
    spawn: number[];
    exit: number[];
    race?: unknown;
}

export interface RegistrationOptions {
    gameVersion: string;
    rankingSince?: string | null;
    kept?: string[];
    now: string;
}

export const SEMVER: RegExp;
export function versionKey(v: string): number;
export function versionKeySql(col: string): string;
export function levelRegistrationSql(l: RegisteredLevel, options: RegistrationOptions): string[];
export function manifestVersions(manifest: unknown): { gameVersion: string; rankingSince: string | null };
