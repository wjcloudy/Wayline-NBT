// Render both install icons and the one-colour Android notification from
// a single, independent vector. The ordinary builds use checked-in assets.
const fs = require("node:fs");
const { chromium } = require(process.env.PW || "playwright");
(async () => {
  const src = fs.readFileSync("release/icon.svg", "utf8");
  const browser = await chromium.launch({ ...(process.env.EDGE ? {channel:"msedge"} : {}) });
  try {
    const page = await browser.newPage({ viewport:{width:256,height:256}, deviceScaleFactor:2 });
    await page.setContent('<style>body{margin:0}svg{display:block}</style>'+src);
    fs.mkdirSync("android-auto/app/src/main/res/drawable-nodpi", {recursive:true});
    await page.screenshot({ path:"android-auto/app/src/main/res/drawable-nodpi/wayline_badge.png", omitBackground:true });
    await page.screenshot({ path:"release/icon.png", scale:"css", omitBackground:true });
    // Include the blue lip in the cutout so the W stays open at 24 dp.
    const shape = await page.locator("#badge").getAttribute("d") + " " + await page.locator("#inlay").getAttribute("d");
    if (!shape || !/^[-.MLQHVZ0-9 ]+$/.test(shape)) throw new Error("Unexpected mark geometry");
    fs.writeFileSync("android-auto/app/src/main/res/drawable/mark.xml",
      '<vector xmlns:android="http://schemas.android.com/apk/res/android" android:width="24dp" android:height="24dp" android:viewportWidth="256" android:viewportHeight="256">\n' +
      '    <group>\n' +
      '        <path android:fillColor="#ffffff" android:fillType="evenOdd" android:pathData="'+shape+'"/>\n' +
      '    </group>\n</vector>\n');
  } finally { await browser.close(); }
})().catch(e => { console.error(e); process.exitCode = 1; });
