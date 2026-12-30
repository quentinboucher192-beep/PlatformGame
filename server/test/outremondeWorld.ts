// The world of L'Outremonde as the site reads it (scripts/outremonde-catalog.mjs, readWorld): data/outremonde/monde.json
// names its files, the first holds the world's head (revision, origine, regions); the rooms, passages, objects and events
// are those of all the files.
import mondeText from "../../data/outremonde/monde.json?raw";

const texts = import.meta.glob("../../data/outremonde/*.json", { query: "?raw", import: "default", eager: true }) as Record<string, string>;

export function outremondeWorld(): any {
    const names: string[] = JSON.parse(mondeText).fichiers.map((f: any) => f.fichier);
    const [head, ...rest] = names.map((n) => JSON.parse(texts[`../../data/${n}`] ?? "null"));
    const om = head.metadata.outremonde;
    for (const f of rest) {
        head.objects.push(...(f.objects ?? []));
        head.events = [...(head.events ?? []), ...(f.events ?? [])];
        om.rooms.push(...(f.metadata?.outremonde?.rooms ?? []));
        om.passages = [...(om.passages ?? []), ...(f.metadata?.outremonde?.passages ?? [])];
    }
    return head;
}

/** Les passages cachés: the world as the public wiki tells it — without the nooks of the forms (passages « secret »: 1)
 *  nor what the game camouflages as rock (objects « camoufle »), as scripts/outremonde-catalog.mjs leaves them out. */
export function publicWorld(world: any): any {
    const om = world.metadata.outremonde;
    om.passages = (om.passages ?? []).filter((p: any) => !p.secret);
    world.objects = world.objects.filter((o: any) => !o.props?.camoufle);
    return world;
}
