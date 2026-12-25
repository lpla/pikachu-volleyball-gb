import { loadGame } from './sameboy.js';

const $ = (selector) => document.querySelector(selector);
const canvas = $('canvas');
const lcd = canvas.getContext('2d', { alpha: false });
const help = $('dialog');
const status = $('#status');
const resume = $('#resume');
const sound = $('#sound');
let core, image;
let color = true;
let running = false;
let request = 0;

// The mask is the order in SameBoy's joypad.h, not the hardware JOYP register.
const buttons = { Right: 1, Left: 2, Up: 4, Down: 8, A: 16, B: 32, Select: 64, Start: 128 };
const keys = {
  ArrowRight: buttons.Right,
  ArrowLeft: buttons.Left,
  ArrowUp: buttons.Up,
  ArrowDown: buttons.Down,
  KeyZ: buttons.A,
  KeyX: buttons.B,
  ShiftLeft: buttons.Select,
  ShiftRight: buttons.Select,
  Enter: buttons.Start,
  NumpadEnter: buttons.Start,
};
const controls = document.querySelectorAll('[data-key], [data-bit]');
const held = new Map();
let pressed = 0;
let tapped = 0;

// Each finger (or keyboard key) owns its own mask. Releasing a jump must
// never cancel a direction held by another finger. Latch sub-frame taps.
function updateInput(source, mask = 0) {
  if (mask) held.set(source, mask);
  else held.delete(source);
  let next = 0;
  for (const bits of held.values()) next |= bits;
  if (pressed === next) return;
  tapped |= next & ~pressed;
  pressed = next;
  for (const el of controls) {
    const bit = buttons[el.dataset.key] || Number(el.dataset.bit);
    el.classList.toggle('pressed', !!(pressed & bit));
  }
}

function direction(event) {
  const box = $('#pad').getBoundingClientRect();
  const x = (event.clientX - box.left) / box.width - 0.5;
  const y = (event.clientY - box.top) / box.height - 0.5;
  const threshold = Math.max(0.1, Math.max(Math.abs(x), Math.abs(y)) * 0.42);
  // Overlapping sectors let one thumb aim diagonally while the other hits B.
  const horizontal = x > threshold ? buttons.Right : x < -threshold ? buttons.Left : 0;
  const vertical = y > threshold ? buttons.Down : y < -threshold ? buttons.Up : 0;
  return horizontal | vertical;
}

for (const el of document.querySelectorAll('#pad, [data-key]')) {
  const isPad = el.id === 'pad';
  el.addEventListener('pointerdown', (event) => {
    if (!running || event.button !== 0) return;
    event.preventDefault();
    focusGame();
    el.setPointerCapture(event.pointerId);
    updateInput(event.pointerId, isPad ? direction(event) : buttons[el.dataset.key]);
  });
  if (isPad) {
    el.addEventListener('pointermove', (event) => {
      if (running && el.hasPointerCapture(event.pointerId)) {
        updateInput(event.pointerId, direction(event));
      }
    });
  }
  el.addEventListener('lostpointercapture', (event) => updateInput(event.pointerId));
  el.addEventListener('contextmenu', (event) => event.preventDefault());
  // Native keyboard activation and screen-reader clicks have no pointerdown.
  if (!isPad)
    el.addEventListener('click', (event) => {
      if (running && event.detail === 0) {
        focusGame();
        tapped |= buttons[el.dataset.key];
      }
    });
}

window.addEventListener('keydown', (event) => {
  if (event.altKey || event.ctrlKey || event.metaKey || help.open || !core) return;
  if (event.target instanceof HTMLButtonElement && event.code === 'Enter') return;
  const bit = keys[event.code];
  if (!bit && !['KeyH', 'KeyM'].includes(event.code)) return;
  event.preventDefault();
  if (event.repeat) return;
  if (!running) return continueGame();
  if (event.code === 'KeyH') return showHelp();
  if (event.code === 'KeyM') return toggleSound();
  focusGame();
  updateInput(event.code, bit);
});
window.addEventListener('keyup', (event) => updateInput(event.code));

// Use Web Audio's sample clock when available. Starting an AudioContext
// requires a user gesture in Safari, even inside a click-to-play iframe.
let audio, output;
let muted = false;
let nextFrame;
const lead = 0.04;

function showSound() {
  const on = !muted && audio?.state === 'running';
  sound.classList.toggle('on', on);
  const title = on ? 'Mute sound' : 'Enable sound';
  sound.title = title + ' (M)';
  sound.setAttribute('aria-label', title);
}

function focusGame() {
  canvas.focus({ preventScroll: true });
  if (muted || !window.AudioContext) return;
  if (!audio) {
    try {
      audio = new AudioContext({ latencyHint: 'interactive' });
    } catch {
      // Keep input and video alive if the browser has no available audio device.
      muted = true;
      sound.disabled = true;
      sound.title = 'Audio unavailable';
      return;
    }
    audio.onstatechange = () => {
      nextFrame = undefined;
      showSound();
    };
  }
  if (!output) {
    output = audio.createGain();
    output.connect(audio.destination);
  }
  if (audio.state !== 'running') audio.resume().catch(showSound);
  showSound();
}

function silence() {
  // Detach all scheduled samples, including the lookahead, in one operation.
  output?.disconnect();
  output = undefined;
  if (audio?.state === 'running') audio.suspend().catch(showSound);
  nextFrame = undefined;
  showSound();
}

function toggleSound() {
  if (!running) return;
  muted = !muted && audio?.state === 'running';
  if (muted) silence();
  focusGame();
}

function playSamples(count, at) {
  const buffer = audio.createBuffer(2, count, core.rate);
  for (let side = 0; side < 2; side++) {
    buffer.copyToChannel(core.stereo[side].subarray(0, count), side);
  }
  const source = audio.createBufferSource();
  source.buffer = buffer;
  source.connect(output);
  source.start(at);
}

// One call to frame() advances to the next LCD refresh. The number of
// stereo samples is the elapsed emulated time, even while the ROM turns
// the LCD off to replace graphics. Never assume one refresh per browser
// repaint. At 120 Hz some repaints need no work, at 30 Hz most need two.
function render() {
  if (!running) return;
  const audible = output && audio.state === 'running';
  const now = audible ? audio.currentTime : performance.now() / 1000;
  if (nextFrame === undefined || nextFrame < now - lead) nextFrame = now;
  let frames = 0;
  try {
    while (nextFrame <= now && frames < 4) {
      const count = core.frame(pressed | tapped);
      tapped = 0;
      if (audible && count) playSamples(count, nextFrame + lead);
      nextFrame += count / core.rate;
      frames++;
    }
    if (frames) lcd.putImageData(image, 0, 0);
    request = requestAnimationFrame(render);
  } catch (error) {
    fail(error);
  }
}

function pause() {
  if (!running) return;
  running = false;
  cancelAnimationFrame(request);
  held.clear();
  updateInput(null);
  tapped = 0;
  silence();
  resume.hidden = help.open;
}

function continueGame() {
  if (!core || help.open || running || document.hidden) return;
  resume.hidden = true;
  running = true;
  focusGame();
  render();
}

function showHelp() {
  if (!running) return;
  $('#switch').textContent = color ? 'Restart in GB' : 'Restart in GBC';
  help.showModal();
  pause();
}

function fail(error) {
  console.error(error);
  pause();
  core = null;
  resume.hidden = true;
  status.hidden = false;
  status.textContent =
    'Could not start the player. Reload the page or download PikaVolley.gb below.';
}

sound.onclick = toggleSound;
canvas.onpointerdown = focusGame;
// A touch gesture grants audio activation on release in some browsers.
// Do not delay the actual button input until then.
window.addEventListener('pointerup', (event) => {
  if (running && event.pointerType === 'touch' && audio?.state === 'suspended' && !muted) {
    audio.resume().catch(showSound);
  }
});
$('#help').onclick = showHelp;
$('#close').onclick = () => help.close();
$('#switch').onclick = () => {
  try {
    color = !color;
    core.start(color);
    help.close();
  } catch (error) {
    help.close();
    fail(error);
  }
};
help.onclose = continueGame;
resume.onclick = continueGame;
window.addEventListener('blur', pause);
document.addEventListener('visibilitychange', () => {
  if (document.hidden) pause();
});

async function fetchFile(path) {
  const response = await fetch(path);
  if (!response.ok) throw new Error(path + ' returned HTTP ' + response.status);
  return response.arrayBuffer();
}

async function start() {
  core = await loadGame(fetchFile);
  core.start(color);
  image = new ImageData(core.pixels, 160, 144);
  status.hidden = true;
  running = true;
  canvas.focus({ preventScroll: true });
  render();
  if (document.hidden) pause();
}

start().catch(fail);
