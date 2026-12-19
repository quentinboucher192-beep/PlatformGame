// A small DOM builder: every text goes in as text (never as HTML).

/**
 * h("button", {class: "x", onclick: f, "aria-pressed": "true"}, "text", child…) — attributes starting with
 * "on" are listeners; false / null / undefined attributes are left out; strings become text nodes.
 */
export function h(tag, attrs = {}, ...children) {
    const el = document.createElement(tag);
    for (const [k, v] of Object.entries(attrs ?? {})) {
        if (v === false || v === null || v === undefined) continue;
        if (k.startsWith("on") && typeof v === "function") el.addEventListener(k.slice(2), v);
        else if (k === "class") el.className = v;
        else if (k === "style") el.style.cssText = v; // through the CSSOM: the site's CSP refuses style attributes
        else if (k === "dataset") Object.assign(el.dataset, v);
        else if (v === true) el.setAttribute(k, "");
        else el.setAttribute(k, String(v));
    }
    append(el, children);
    return el;
}

function append(el, children) {
    for (const c of children) {
        if (c === null || c === undefined || c === false) continue;
        if (Array.isArray(c)) append(el, c);
        else el.append(c instanceof Node ? c : document.createTextNode(String(c)));
    }
}

/** Empties `el` and puts `children` in it. */
export function fill(el, ...children) {
    el.replaceChildren();
    append(el, children);
    return el;
}

/** Text folded for a search: lower case, without accents. */
export function fold(s) {
    return String(s ?? "")
        .normalize("NFD")
        .replace(/[̀-ͯ]/g, "")
        .toLowerCase();
}

/** Reads a value kept in this browser (null when storage is unavailable). */
export function load(key) {
    try {
        const v = localStorage.getItem(key);
        return v === null ? null : JSON.parse(v);
    } catch {
        return null;
    }
}

/** Keeps a value in this browser (silently nothing when storage is unavailable). */
export function save(key, value) {
    try {
        localStorage.setItem(key, JSON.stringify(value));
    } catch {
        // Private browsing or storage refused: the choice is not kept.
    }
}
