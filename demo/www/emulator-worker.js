// Runs the AT90S1200 with its memories in simavr, so that the page stays responsive.
//
// Receives { firmware, image } once, { input: string } for the UART and { visible: boolean }.
// Posts { output: Uint8Array } from the UART, { leds } with the part of the time that each LED is on,
// { megahertz } each second, { stopped: true } after HALT and { error: string }.

import createEmulator from "./emulator.js";

const CYCLES_PER_MS = 12000;
const STEP_MS = 16; // Real time between two updates of the page
const MAX_LAG_MS = 250; // The program runs slower when the computer is later than this

const input = [];
let emulator;
let visible = true;
let timer;
let time; // Wall clock of the simulated time
const nextStep = new MessageChannel(); // Starts the next step at once
nextStep.port1.onmessage = ({ data }) => data === run && step();
let run = 0; // Changes when the page hides or shows, so that an old message does not start a step
const measured = { start: 0, ms: 0 };

/** Runs one millisecond of simulated time, and moves the bytes of the UART. */
function runMillisecond(output) {
  const isRunning = emulator._demo_run(CYCLES_PER_MS);
  while (input.length && emulator._demo_send(input[0])) input.shift();
  for (let byte; (byte = emulator._demo_receive()) >= 0; ) output.push(byte);
  return isRunning;
}

function postSpeed(now) {
  const elapsed = now - measured.start;
  if (elapsed < 1000) return;
  postMessage({ megahertz: (measured.ms * CYCLES_PER_MS) / elapsed / 1000 });
  Object.assign(measured, { start: now, ms: 0 });
}

function step() {
  const now = performance.now();
  time = Math.max(time, now - MAX_LAG_MS);
  const output = [];
  let isRunning = true;
  let ms = 0;
  while (isRunning && time < now && performance.now() - now < STEP_MS) {
    isRunning = runMillisecond(output);
    time++;
    ms++;
  }
  measured.ms += ms;
  if (output.length) postMessage({ output: new Uint8Array(output) });
  if (!isRunning) {
    postMessage({ stopped: true });
    return;
  }
  if (ms) {
    const [status, rx, tx] = [0, 1, 2].map((led) => emulator._demo_led_cycles(led) / (ms * CYCLES_PER_MS));
    postMessage({ leds: { status, rx, tx } });
  }
  postSpeed(now);
  // A processor that saves energy speeds up only when the work continues without a pause
  if (time < now) nextStep.port2.postMessage(run);
  else timer = setTimeout(step, STEP_MS);
}

function resume() {
  time = measured.start = performance.now();
  measured.ms = 0;
  step();
}

async function start(firmware, image) {
  emulator = await createEmulator();
  if (emulator._demo_init() !== 0) throw new Error("cannot start the emulator");
  emulator.HEAPU8.set(new Uint8Array(firmware), emulator._demo_flash());
  emulator.HEAPU8.set(new Uint8Array(image), emulator._demo_eeprom());
  if (visible) resume();
}

const postError = (error) => postMessage({ error: String(error?.message ?? error) });

onmessage = ({ data }) => {
  if (data.firmware) start(data.firmware, data.image).catch(postError);
  else if (data.input) input.push(...new TextEncoder().encode(data.input));
  else {
    visible = data.visible;
    run++;
    clearTimeout(timer);
    if (visible && emulator) resume();
  }
};
