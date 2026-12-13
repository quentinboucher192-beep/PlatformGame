// Types of site-i18n-lib.mjs (used by test/siteI18n.test.ts).
export function siteStrings(files: Record<string, string>): string[];
export function slots(s: string): string;
export function siteDictionary(texts: string[], strings: Record<string, string>): { dict: Record<string, string>; missing: string[]; badSlots: string[] };
export function namesDictionary(strings: Record<string, string>): Record<string, string>;
export function serialize(dict: Record<string, string>): string;
