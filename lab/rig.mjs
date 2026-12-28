// Shared setup for scripts: the real ROM in Portfoliator's headless emulator, a card in A:. The generic part of the Portfolio WiFi
// Bridge repository's tools/pofo-lab/rig.mjs (without the bridge on the parallel port); keep bootFromCard alike in both.
import path from 'node:path';
import fs from 'node:fs';
import { fileURLToPath, pathToFileURL } from 'node:url';

const here = path.dirname(fileURLToPath(import.meta.url));
export const dir = process.env.PORTFOLIATOR_DIR || path.resolve(here, 'portfoliator');   // gitignored: Portfoliator + the ROM files
const imp = (p) => import(pathToFileURL(path.join(dir, p)).href);
export const H = await imp('tools/pofo-headless.mjs');
const fat12 = await imp('js/ui/fat12.js');
const KEYMAP = (await imp('js/emu/keyboard.js')).DEFAULT_KEYMAP;

/** A card with CONFIG.SYS and/or AUTOEXEC.BAT in its root boots like a Portfolio set up with them: the ROM reads both from C: only and
 *  a cold boot empties C:, so they are copied there with every driver CONFIG.SYS names (DEVICE=...\NAME.SYS, when the card has it), and
 *  the machine is warm-booted (Ctrl-Alt-Del). Without AUTOEXEC.BAT the date and time questions are answered with Enter. A card without
 *  either boots as before. Used by the MCP plugin (mcp/boot-plugin.mjs) after every pofo_boot. */
export function bootFromCard({ machine, cpu }) {
  const card = machine.cardA; if (!card) return;
  const has = (n) => fat12.readFile(card.data, n) !== null;
  if (!has('CONFIG.SYS') && !has('AUTOEXEC.BAT')) return;
  const config = has('CONFIG.SYS') ? Buffer.from(fat12.readFile(card.data, 'CONFIG.SYS')).toString('latin1') : '';
  const drivers = [...config.matchAll(/^\s*DEVICE\s*=\s*(\S+)/gim)].map((m) => m[1].split(/[\\:]/).pop());
  for (const f of ['CONFIG.SYS', 'AUTOEXEC.BAT', ...drivers].filter(has)) { H.type(machine, cpu, `COPY A:${f} C:\n`); H.run(machine, cpu, 1500); }
  const kb = machine.keyboard, keys = ['ControlLeft', 'AltLeft', 'Delete'].map((k) => KEYMAP[k]);
  for (const k of keys) { kb.keyDown(k); H.run(machine, cpu, 100); }
  H.run(machine, cpu, 300);
  for (const k of [...keys].reverse()) { kb.keyUp(k); H.run(machine, cpu, 100); }
  H.run(machine, cpu, 12000);                                    // the ROM, CONFIG.SYS's drivers, then AUTOEXEC.BAT
  if (!has('AUTOEXEC.BAT')) { H.type(machine, cpu, '\n'); H.run(machine, cpu, 600); H.type(machine, cpu, '\n'); H.run(machine, cpu, 1500); }   // date, time
}

export function cardPath(arg) {
  const f = arg || path.join(here, 'build', 'tools.rom');
  if (!fs.existsSync(f)) throw new Error(`no card image ${f}: run lab/make-card.sh first`);
  return f;
}

/** Boots to the DOS prompt with the card in A: (card: false = no card), then runs the card's CONFIG.SYS / AUTOEXEC.BAT. */
export function startMachine({ card, writable = false } = {}) {
  if (!H.romsAvailable()) throw new Error(`ROM files missing in ${dir}/rom`);
  const { machine, cpu } = H.boot();
  if (card !== false) machine.insertCardA(new Uint8Array(fs.readFileSync(cardPath(card))), writable);
  machine.reset(); cpu.reset();
  H.bootToPrompt(machine, cpu);
  bootFromCard({ machine, cpu });
  return { machine, cpu };
}

export const screenText = (ctx) => H.screen(ctx.machine).join('\n');
