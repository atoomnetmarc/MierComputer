// Draws the MierComputer board with its LEDs and a USB cable. One unit is one millimeter.

const WIDTH = 112; // The board and the USB cable on the right
const BOARD = 99.06;
const SCALE = 12; // Pixels per millimeter

const LEDS = {
  power: { x: 7.62, y: 59.69, color: "60 255 90" },
  status: { x: 53.34, y: 91.44, color: "255 50 40" },
  rx: { x: 58.42, y: 91.44, color: "255 200 40" },
  tx: { x: 63.5, y: 91.44, color: "255 200 40" },
};

const image = new Image();
image.src = "images/board.webp";
await image.decode();

function box(context, x, y, width, height, radius, color) {
  context.fillStyle = color;
  context.beginPath();
  context.roundRect(x, y, width, height, radius);
  context.fill();
}

/** Color of a round or bent surface with light from the top. */
function shine(context, y, height, dark, light) {
  const gradient = context.createLinearGradient(0, y, 0, y + height);
  gradient.addColorStop(0, dark);
  gradient.addColorStop(0.3, light);
  gradient.addColorStop(1, dark);
  return gradient;
}

function drawUsb(context) {
  box(context, 103, 75.2, 12, 4.4, 0, shine(context, 75.2, 4.4, "#1c1d20", "#4a4d52")); // Cable
  box(context, 97, 72.6, 9, 9.6, 1.4, shine(context, 72.6, 9.6, "#17181a", "#3b3d42")); // Plug
  box(context, 82.4, 71.4, 17.4, 12, 0.5, shine(context, 71.4, 12, "#8d9094", "#d9dbdd")); // Connector
  for (const y of [74.2, 79.6]) box(context, 87, y, 6, 1, 0.3, "#6d7074");
}

function drawChipLabel(context) {
  context.save();
  context.translate(49.53, 50.8);
  context.rotate(-Math.PI / 2);
  context.fillStyle = "#c4c4c0";
  context.textAlign = "center";
  context.font = "bold 1.9px system-ui, sans-serif";
  context.fillText("AT90S1200", 0, -0.2);
  context.font = "1.5px system-ui, sans-serif";
  context.fillText("12PC", 0, 1.8);
  context.restore();
}

function drawLed(context, { x, y, color }, level) {
  if (!level) return;
  const glow = context.createRadialGradient(x, y, 0.3, x, y, 5);
  glow.addColorStop(0, `rgb(${color} / ${level})`);
  glow.addColorStop(0.3, `rgb(${color} / ${0.45 * level})`);
  glow.addColorStop(1, `rgb(${color} / 0)`);
  context.fillStyle = glow;
  context.fillRect(x - 5, y - 5, 10, 10);
}

/**
 * @param {HTMLCanvasElement} canvas
 * @param {{status: number, rx: number, tx: number}} levels Part of the time that each LED is on
 */
export function drawBoard(canvas, levels) {
  if (canvas.width !== WIDTH * SCALE) Object.assign(canvas, { width: WIDTH * SCALE, height: Math.round(BOARD * SCALE) });
  const context = canvas.getContext("2d");
  context.setTransform(SCALE, 0, 0, SCALE, 0, 0);
  context.clearRect(0, 0, WIDTH, BOARD);
  context.drawImage(image, 0, 0, BOARD, BOARD);
  drawUsb(context);
  drawChipLabel(context);
  // The eye sees short pulses brighter than their part of the time
  for (const [name, led] of Object.entries(LEDS)) drawLed(context, led, name === "power" ? 1 : Math.sqrt(levels[name]));
}
