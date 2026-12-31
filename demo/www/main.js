// Demo page: runs MierComputer on the emulated AT90S1200 and shows the board and a terminal.

import { Terminal } from "./xterm.mjs";
import { drawBoard } from "./board.js";
import { PROGRAMS } from "./programs.js";

const COLUMNS = 80;
const ROWS = 24;
const OFF = { status: 0, rx: 0, tx: 0 };

const boardElement = document.getElementById("board");
const terminalElement = document.getElementById("terminal");
const programElement = document.getElementById("program");
const textElement = document.getElementById("text");
const layersElement = document.getElementById("layers");
const topLayerElement = document.getElementById("top-layer");
const keysElement = document.getElementById("keys");
const statusElement = document.getElementById("status");

const terminal = new Terminal({ convertEol: true, fontFamily: "monospace", theme: { background: "#000000" } });
let worker;

function showStatus(text, isError = false) {
  statusElement.textContent = text;
  statusElement.className = isError ? "error" : "";
}

const showError = (error) => showStatus(`The demo stopped: ${error.message ?? error}`, true);

async function load(path) {
  const response = await fetch(path);
  if (!response.ok) throw new Error(`cannot load ${path} (HTTP ${response.status})`);
  return response.arrayBuffer();
}

/** Makes the characters as large as the page allows. */
function fitTerminal() {
  const context = document.createElement("canvas").getContext("2d");
  context.font = "100px monospace";
  const characterWidth = context.measureText("W").width / 100;
  terminal.options.fontSize = Math.max(6, Math.floor((terminalElement.clientWidth / terminal.cols / characterWidth) * 4) / 4);
}

const send = (input) => worker?.postMessage({ input });

function showKeys(keys) {
  keysElement.replaceChildren(...keys.map(([character, label]) => {
    const button = document.createElement("button");
    button.type = "button";
    button.textContent = label;
    button.onpointerdown = (event) => event.preventDefault(); // The terminal keeps the focus
    button.onclick = () => send(character);
    return button;
  }));
}

function showMessage({ output, leds, megahertz, stopped, error }) {
  if (output) terminal.write(output);
  else if (leds) drawBoard(boardElement, leds);
  else if (megahertz) showStatus(`Running at ${megahertz.toFixed(1)} of 12 MHz`);
  else if (stopped) {
    drawBoard(boardElement, OFF);
    showStatus("The program stopped. Press Reset to start it again.");
  } else if (error) showError(error);
}

/** Puts the program in the EEPROM and switches the board on. */
async function start() {
  const name = programElement.value;
  const { text, keys, riscv, columns = COLUMNS, rows = ROWS } = PROGRAMS[name];
  worker?.terminate();
  worker = undefined;
  textElement.textContent = text;
  layersElement.hidden = !riscv;
  topLayerElement.textContent = riscv ?? "";
  showKeys(keys);
  terminal.write("\x1bc"); // Reset, after the output of the previous program that still waits
  terminal.resize(columns, rows);
  fitTerminal();
  drawBoard(boardElement, OFF);
  showStatus("Starting...");

  const [firmware, image] = await Promise.all([load("firmware.bin"), load(`programs/${name}.bin`)]);
  if (name !== programElement.value || worker) return; // The visitor chose another program
  worker = new Worker("emulator-worker.js", { type: "module" });
  worker.onmessage = ({ data }) => showMessage(data);
  worker.onerror = (event) => showError(event.message);
  worker.postMessage({ visible: !document.hidden });
  worker.postMessage({ firmware, image }, [firmware, image]);
}

function addPrograms(label, programs) {
  const group = document.createElement("optgroup");
  group.label = label;
  group.append(...programs.map(([name, { title }]) => new Option(title, name)));
  programElement.append(group);
}

const programs = Object.entries(PROGRAMS);
addPrograms("MierComputer programs", programs.filter(([, { riscv }]) => !riscv));
addPrograms("\u2605 RISC-V emulator on MierComputer", programs.filter(([, { riscv }]) => riscv));
terminal.open(terminalElement);
terminal.onData(send);
const restart = () => {
  start().catch(showError);
  terminal.focus();
};
programElement.onchange = restart;
document.getElementById("reset").onclick = restart;
document.getElementById("riscv").onclick = () => {
  programElement.value = "riscv-calc";
  restart();
};
window.onresize = fitTerminal;
document.onvisibilitychange = () => worker?.postMessage({ visible: !document.hidden });
restart();
