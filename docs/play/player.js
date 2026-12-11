"use strict";

const games = {
  midway: { title: "Midway Campaign", rom: "MIDWAY.NES", guide: "midway/README.md" },
  startrek: { title: "Super Star Trek", rom: "STARTREK.NES", guide: "startrek/startrek.md" }
};
const selection = new URLSearchParams(location.search).get("game");
const gameId = Object.hasOwn(games, selection) ? selection : "midway";
const game = games[gameId];
const screen = document.querySelector("canvas");
const statusLine = document.querySelector("#status");
document.title = game.title + " · TRS-80 Game Room";
document.querySelector('[data-game="' + gameId + '"]').setAttribute("aria-current", "page");
document.querySelector("#guide").href = "https://github.com/jmrothberg/TRS-80-Simulator/blob/main/jalecoTRS-80/" + game.guide;
screen.setAttribute("aria-label", game.title + " game screen");

async function play() {
  const response = await fetch("roms/" + game.rom);
  if (!response.ok) throw new Error("Cartridge download failed (" + response.status + ")");
  const context = screen.getContext("2d", {alpha: false});
  const image = context.createImageData(256, 240);
  const pixels = new Uint32Array(image.data.buffer);
  const nes = new jsnes.NES({
    emulateSound: false,
    onFrame(frame) {
      for (let i = 0; i < pixels.length; ++i) pixels[i] = frame[i] | 0xff000000;
      context.putImageData(image, 0, 0);
    }
  });
  nes.loadROM(new Uint8Array(await response.arrayBuffer()));
  const keys = {ArrowUp:"UP", ArrowDown:"DOWN", ArrowLeft:"LEFT", ArrowRight:"RIGHT",
    KeyZ:"A", Space:"A", KeyX:"B", Enter:"START"};
  const held = new Map();
  const pulse = new Set();
  const applied = new Set();
  function hold(source, name) {
    if (!held.has(source)) pulse.add(name);
    held.set(source, name);
  }
  function keyboard(e, down) {
    const letter = e.key.toUpperCase();
    const name = letter === "A" || letter === "B" ? letter : keys[e.code];
    if (!down) {
      if (held.delete(e.code)) e.preventDefault();
      return;
    }
    if (!name || e.metaKey || e.ctrlKey || e.altKey || e.target.closest("a,button")) return;
    e.preventDefault();
    hold(e.code, name);
  }
  window.addEventListener("keydown", e => keyboard(e,true));
  window.addEventListener("keyup", e => keyboard(e,false));
  for (const button of document.querySelectorAll("button[data-button]")) {
    button.addEventListener("pointerdown", e => {
      e.preventDefault();
      button.setPointerCapture(e.pointerId);
      button.classList.add("pressed");
      hold(e.pointerId,button.dataset.button);
    });
    button.addEventListener("lostpointercapture", e => {
      held.delete(e.pointerId);
      button.classList.remove("pressed");
    });
    button.addEventListener("click", e => { if (e.detail === 0) pulse.add(button.dataset.button); });
  }
  function clearInput() {
    held.clear(); pulse.clear();
    for (const name of applied) nes.buttonUp(1,jsnes.Controller["BUTTON_"+name]);
    applied.clear();
    document.querySelectorAll(".pressed").forEach(button => button.classList.remove("pressed"));
  }
  window.addEventListener("blur",clearInput);
  function step() {
    const active = new Set([...held.values(), ...pulse]);
    pulse.clear();
    const pad = Array.from(navigator.getGamepads?.() || []).find(p => p?.mapping === "standard");
    if (pad) {
      for (const [name,index] of Object.entries({A:0,B:1,START:9,UP:12,DOWN:13,LEFT:14,RIGHT:15})) {
        if (pad.buttons[index]?.pressed) active.add(name);
      }
      if (pad.axes[0] < -.5) active.add("LEFT");
      if (pad.axes[0] > .5) active.add("RIGHT");
      if (pad.axes[1] < -.5) active.add("UP");
      if (pad.axes[1] > .5) active.add("DOWN");
    }
    for (const name of applied) if (!active.has(name)) nes.buttonUp(1,jsnes.Controller["BUTTON_"+name]);
    for (const name of active) if (!applied.has(name)) nes.buttonDown(1,jsnes.Controller["BUTTON_"+name]);
    applied.clear();
    for (const name of active) applied.add(name);
    nes.frame();
  }
  const interval = 1000 / 60;
  let last;
  document.addEventListener("visibilitychange", () => { last = undefined; clearInput(); });
  function tick(now) {
    if (!document.hidden) {
      last = Math.max(last ?? now-interval, now-3*interval);
      try {
        while (now-last >= interval) { step(); last += interval; }
      } catch (err) { showError(err); return; }
    }
    requestAnimationFrame(tick);
  }
  screen.focus({preventScroll:true});
  statusLine.hidden = true;
  requestAnimationFrame(tick);
}
function showError(error) {
  statusLine.hidden = false;
  statusLine.textContent = "Unable to play " + game.title + ". Reload to try again.";
  console.error(error);
}
play().catch(showError);
