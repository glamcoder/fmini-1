// SPDX-License-Identifier: GPL-3.0-only
// WASI smoke test for the published Fmini-1 Pro builds.
import assert from "node:assert/strict";
import fs from "node:fs";

for (const path of process.argv.slice(2)) {
  const { instance } = await WebAssembly.instantiate(fs.readFileSync(path), {});
  const fw = instance.exports;
  fw._initialize();
  fw.web_nor_erase();
  fw.web_boot();

  function render(blocks) {
    let peak = 0;
    for (let i = 0; i < blocks; i++) {
      fw.web_render(128);
      for (const sample of new Float32Array(fw.memory.buffer, fw.web_out_l(), 128))
        peak = Math.max(peak, Math.abs(sample));
    }
    return peak;
  }

  const screen = () => new Uint16Array(fw.memory.buffer, fw.web_screen(), 240 * 240).slice();
  render(40);
  const splash = screen();
  assert.ok(new Set(splash).size > 4, path + " splash renders");
  assert.equal(render(1160), 0, path + " stays silent through boot");
  const home = screen();
  assert.ok(new Set(home).size > 10 && home.some((color, i) => color !== splash[i]), path + " reaches the instrument screen");
  fw.web_midi(0x90, 64, 100);
  assert.ok(render(90) > 0.01, path + " plays a MIDI note");
  fw.web_midi(0x80, 64, 0);
  console.log(path + " passed boot, display and MIDI smoke tests");
}
