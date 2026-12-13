// Rasterise SVG drawings to PNG with the Chromium that Playwright drives (tools/texture_ai/draw_textures.py).
//   node raster.cjs jobs.json      jobs.json = [{"svg": "a.svg", "png": "a.png", "width": 128, "height": 128}, …]
// Transparent background, exact size; the page loads nothing from the network (every request is refused).
"use strict";
const { chromium } = require("playwright");
const { readFileSync } = require("node:fs");

async function main() {
    const jobs = JSON.parse(readFileSync(process.argv[2], "utf8"));
    const browser = await chromium.launch();
    try {
        const page = await browser.newPage({ viewport: { width: 64, height: 64 }, deviceScaleFactor: 1 });
        await page.route("**/*", (route) => route.abort());
        for (const job of jobs) {
            const svg = readFileSync(job.svg, "utf8");
            await page.setViewportSize({ width: job.width, height: job.height });
            await page.setContent(
                "<!doctype html><html><head><style>html,body{margin:0;padding:0;background:transparent}" +
                    `svg{display:block;width:${job.width}px;height:${job.height}px}</style></head><body>${svg}</body></html>`,
            );
            await page.screenshot({ path: job.png, omitBackground: true, clip: { x: 0, y: 0, width: job.width, height: job.height } });
        }
    } finally {
        await browser.close();
    }
}

main().catch((e) => {
    console.error(e && e.message ? e.message : e);
    process.exit(1);
});
