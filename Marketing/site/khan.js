"use strict";

(() => {
  const film = document.querySelector("#film-player");
  const intro = document.querySelector(".play-film");
  const classic = document.querySelector("#demo-audio");
  const play = document.querySelector("#loop-play");
  const status = document.querySelector("#clip-status");
  const fallback = document.querySelector(".fallback-clip");
  const stages = [...document.querySelectorAll("[data-stage]")];
  const takes = [...document.querySelectorAll("[data-take]")];
  const canvas = document.querySelector("#clip-wave");
  const paint = canvas.getContext("2d");
  const panel = document.querySelector("#panel-shot");
  const panels = [...document.querySelectorAll("[data-panel]")];
  const alt = {panel: panel.alt, classic: "Classic with the Gain-ghis Khan switch above Warm on the right."};
  const notes = {
    guitar: {
      dry: "Dry guitar. Listen for the first pick attack.",
      diodes: "Pedal alone. Drive 42%, Tone 54%.",
      valves: "Same pedal, both valves on. Heat 76%.",
      beyond: "Both valves, with Beyond at 93%. Listen to the chord decay."
    },
    bass: {
      dry: "Dry bass. Listen for the weight of the first note.",
      valves: "Both valves. Drive 78%, Heat 73%, Blend 80%."
    }
  };
  function select(buttons, selected) {
    for (const b of buttons) b.setAttribute("aria-pressed", String(b === selected));
  }
  panels.forEach(button => button.addEventListener("click", () => {
    const key = button.dataset.panel;
    select(panels, button);
    panel.alt = alt[key];
    panel.src = "assets/khan/" + key + ".png";
  }));

  const buffers = new Map();
  let context, channels = [], start = 0, offset = 0, frame = 0, ticket = 0;
  let playing = false, take = "guitar", stage = "dry";
  const path = (t, s) => "assets/khan/" + t + "-" + s + ".wav";
  function load(t, s) {
    const url = path(t, s);
    if (!buffers.has(url)) {
      buffers.set(url, fetch(url).then(response => {
        if (!response.ok) throw new Error("Missing take");
        return response.arrayBuffer();
      }).then(raw => context.decodeAudioData(raw)).catch(error => {
        buffers.delete(url);
        throw error;
      }));
    }
    return buffers.get(url);
  }
  function position() {
    return channels.length ? Math.max(0, context.currentTime - start) % channels[0].source.buffer.duration : offset;
  }
  let peaks = [];
  function wave() {
    cancelAnimationFrame(frame);
    const {width, height} = canvas;
    paint.clearRect(0, 0, width, height);
    const ratio = position() / (take === "guitar" ? 1.8 : 2.3);
    const step = width / peaks.length;
    for (let i=0; i<peaks.length; i++) {
      const h = Math.max(3, peaks[i]*height);
      paint.fillStyle = i/peaks.length < ratio ? "#f0c482" : "#71caa6";
      paint.fillRect(i*step, (height-h)/2, step*.63, h);
    }
    if (channels.length) frame = requestAnimationFrame(wave);
  }
  function displayWave() {
    peaks = shapes[take + "-" + stage];
    fallback.href = path(take, stage);
    wave();
  }
  function setPlay(on) {
    playing = on;
    play.setAttribute("aria-pressed", String(on));
    play.setAttribute("aria-label", on ? "Pause comparison loop" : "Play comparison loop");
    play.firstElementChild.textContent = on ? "Ⅱ" : "▶";
  }
  function stop(reset = false) {
    ticket++;
    offset = reset ? 0 : position();
    if (playing) status.textContent = "Paused. " + notes[take][stage];
    for (const {source, gain} of channels) {
      source.stop();
      source.disconnect();
      gain.disconnect();
    }
    channels = [];
    setPlay(false);
    wave();
  }
  async function begin() {
    const id = ++ticket;
    film.pause();
    pauseClassic();
    setPlay(true);
    status.textContent = "Loading the " + take + " takes…";
    fallback.hidden = true;
    try {
      context ??= new (window.AudioContext || window.webkitAudioContext)();
      await context.resume();
      if (id !== ticket) return;
      const keys = Object.keys(notes[take]);
      const clips = await Promise.all(keys.map(key => load(take, key)));
      if (id !== ticket) return;
      // Linked starts and a short crossfade keep the same attack in sync.
      const when = context.currentTime + 0.025;
      start = when - offset;
      keys.forEach((key, index) => {
        const source = context.createBufferSource();
        const gain = context.createGain();
        gain.gain.value = key === stage ? 1 : 0;
        source.buffer = clips[index];
        source.loop = true;
        source.connect(gain).connect(context.destination);
        channels.push({key, source, gain});
        source.start(when, offset);
      });
      status.textContent = notes[take][stage];
      wave();
    } catch {
      if (id !== ticket) return;
      stop(true);
      status.textContent = "Couldn’t load the loop. You can play each recording directly.";
      fallback.hidden = false;
    }
  }
  play.addEventListener("click", () => playing ? stop() : begin());
  function choose(key) {
    stage = key;
    select(stages, stages.find(button => button.dataset.stage === stage));
    for (const ch of channels) {
      ch.gain.gain.setTargetAtTime(ch.key === stage ? 1 : 0, context.currentTime, .005);
    }
    status.textContent = notes[take][stage];
    displayWave();
  }
  stages.forEach(button => button.addEventListener("click", () => choose(button.dataset.stage)));
  takes.forEach(button => button.addEventListener("click", () => {
    if (take === button.dataset.take) return;
    const resume = playing;
    stop(true);
    take = button.dataset.take;
    select(takes, button);
    document.querySelector("#clip-length").textContent = take === "guitar" ? "1.8 s LOOP" : "2.3 s LOOP";
    for (const b of stages) b.hidden = !(b.dataset.stage in notes[take]);
    choose("dry");
    if (resume) begin();
  }));
  function watch() {
    pauseClassic();
    stop();
    film.controls = true;
    intro.hidden = true;
    delete film.parentElement.dataset.ready;
    film.play().catch(() => { if (film.error) showVideoLink(); });
  }
  function showVideoLink() {
    intro.hidden = true;
    const link = film.querySelector("a");
    if (link) film.after(link);
  }
  intro.hidden = false;
  film.controls = false;
  film.parentElement.dataset.ready = "";
  intro.addEventListener("click", watch);
  film.addEventListener("click", () => { if (!film.controls) watch(); });
  film.addEventListener("play", () => {
    pauseClassic();
    stop();
    intro.hidden = true;
    film.controls = true;
  });
  classic.addEventListener("play", () => { film.pause(); stop(); });
  film.addEventListener("error", showVideoLink);
  film.querySelector("source").addEventListener("error", showVideoLink);
  window.addEventListener("pagehide", () => stop(true));

  // One measured peak per waveform bar, normalized to the highest in each take.
  const shapes = {"bass-dry":[0.74,0.96,0.58,0.52,0.57,0.61,0.61,0.59,0.51,0.51,0.43,0.36,0.37,0.38,0.37,0.36,0.33,0.32,0.29,0.26,0.25,0.25,0.24,0.23,0.22,0.2,0.2,0.18,0.17,0.17,0.16,0.16,0.15,0.14,0.13,0.07,0.49,0.96,0.58,0.52,0.57,0.56,0.61,0.59,0.56,0.51,0.43,0.36,0.37,0.36,0.38,0.36,0.34,0.32,0.29,0.26,0.25,0.24,0.25,0.23,0.22,0.21,0.2,0.18,0.17,0.17,0.16,0.16,0.15,0.14,0.13,0.07,0.74,0.97,0.82,0.82,0.75,0.68,0.65,0.58,0.54,0.52,0.49,0.45,0.42,0.4,0.38,0.36,0.34,0.32,0.31,0.29,0.27,0.26,0.25,0.23,0.22,0.21,0.2,0.19,0.18,0.17,0.17,0.16,0.15,0.14,0.14,0.1,0.51,0.42,0.65,0.78,0.7,0.67,0.53,0.59,0.53,0.52,0.46,0.45,0.42,0.38,0.38,0.33,0.34,0.3,0.31,0.28,0.28,0.26,0.23,0.23,0.22,0.21,0.2,0.19,0.18,0.17,0.16,0.16,0.15,0.14,0.14,0.06],
    "bass-valves":[0.79,0.8,0.73,0.68,0.68,0.68,0.68,0.66,0.63,0.59,0.56,0.56,0.55,0.54,0.53,0.52,0.5,0.47,0.46,0.44,0.43,0.41,0.36,0.4,0.38,0.36,0.35,0.33,0.32,0.3,0.22,0.29,0.28,0.26,0.27,0.13,0.8,0.8,0.73,0.68,0.68,0.63,0.68,0.66,0.63,0.59,0.56,0.56,0.55,0.48,0.54,0.52,0.5,0.47,0.46,0.44,0.43,0.32,0.41,0.4,0.38,0.36,0.35,0.33,0.32,0.25,0.3,0.29,0.28,0.26,0.27,0.13,0.89,0.97,0.93,0.92,0.91,0.91,0.91,0.9,0.89,0.88,0.88,0.86,0.85,0.84,0.83,0.82,0.8,0.79,0.78,0.76,0.74,0.72,0.72,0.7,0.68,0.66,0.66,0.64,0.62,0.6,0.59,0.57,0.55,0.53,0.52,0.42,0.85,0.9,0.9,0.88,0.81,0.85,0.82,0.83,0.81,0.81,0.78,0.77,0.76,0.73,0.73,0.71,0.69,0.68,0.67,0.65,0.63,0.62,0.59,0.58,0.56,0.54,0.53,0.52,0.5,0.48,0.47,0.45,0.43,0.42,0.42,0.14],
    "guitar-beyond":[0.0,0.0,0.0,0.0,0.02,0.07,0.06,0.05,0.19,0.74,0.78,0.83,0.75,0.94,0.93,0.95,0.95,0.93,0.86,0.83,0.77,0.97,0.81,0.73,0.89,0.9,0.92,0.93,0.94,0.9,0.86,0.8,0.72,0.64,0.58,0.51,0.44,0.38,0.31,0.26,0.18,0.12,0.08,0.05,0.04,0.03,0.02,0.01,0.01,0.01,0.01,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.07,0.87,0.83,0.91,0.89,0.9,0.91,0.89,0.91,0.9,0.9,0.91,0.92,0.92,0.93,0.91,0.92,0.92,0.92,0.88,0.9,0.92,0.91,0.91,0.93,0.93,0.92,0.92,0.91,0.92,0.89,0.88,0.92,0.94,0.94,0.94,0.94,0.92,0.88,0.95,0.89,0.93,0.9,0.88,0.85,0.86,0.81,0.9,0.79,0.64,0.76,0.54,0.27,0.24,0.18,0.17,0.17,0.15,0.08,0.06,0.04,0.03,0.02,0.01,0.01,0.01,0.0,0.01,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0],
    "guitar-diodes":[0.0,0.0,0.0,0.0,0.02,0.07,0.08,0.06,0.17,0.76,0.86,0.97,0.95,0.9,0.86,0.84,0.75,0.72,0.69,0.66,0.66,0.69,0.7,0.81,0.84,0.85,0.82,0.79,0.74,0.69,0.66,0.63,0.59,0.54,0.5,0.46,0.41,0.37,0.32,0.28,0.22,0.16,0.1,0.06,0.05,0.03,0.03,0.02,0.02,0.01,0.01,0.01,0.01,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.06,0.78,0.84,0.78,0.84,0.86,0.78,0.82,0.87,0.82,0.92,0.91,0.94,0.86,0.86,0.84,0.84,0.9,0.86,0.88,0.89,0.92,0.95,0.94,0.9,0.91,0.82,0.85,0.86,0.88,0.87,0.86,0.91,0.9,0.86,0.86,0.86,0.89,0.89,0.89,0.86,0.84,0.77,0.84,0.84,0.82,0.8,0.73,0.75,0.72,0.67,0.45,0.27,0.23,0.16,0.18,0.19,0.11,0.09,0.07,0.05,0.03,0.02,0.01,0.01,0.01,0.01,0.01,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0],
    "guitar-dry":[0.0,0.0,0.0,0.0,0.0,0.01,0.01,0.01,0.02,0.46,0.83,0.84,0.74,0.69,0.66,0.6,0.52,0.4,0.34,0.32,0.29,0.49,0.42,0.55,0.56,0.64,0.59,0.52,0.46,0.39,0.34,0.29,0.24,0.2,0.17,0.15,0.13,0.11,0.1,0.08,0.06,0.04,0.02,0.01,0.01,0.01,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.01,0.38,0.73,0.77,0.87,0.79,0.87,0.73,0.89,0.9,0.8,0.86,0.9,0.81,0.85,0.87,0.87,0.97,0.88,0.9,0.76,0.88,0.86,0.9,0.88,0.82,0.83,0.9,0.93,0.87,0.77,0.67,0.71,0.8,0.77,0.82,0.79,0.65,0.8,0.67,0.65,0.55,0.51,0.65,0.68,0.54,0.52,0.46,0.46,0.46,0.2,0.05,0.03,0.03,0.02,0.02,0.02,0.01,0.01,0.01,0.01,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0],
    "guitar-valves":[0.0,0.0,0.0,0.0,0.03,0.08,0.07,0.06,0.22,0.78,0.83,0.85,0.81,0.93,0.93,0.94,0.93,0.92,0.86,0.83,0.79,0.96,0.82,0.81,0.91,0.93,0.93,0.93,0.93,0.89,0.86,0.81,0.74,0.68,0.62,0.56,0.49,0.43,0.35,0.3,0.22,0.14,0.1,0.06,0.04,0.03,0.02,0.02,0.01,0.01,0.01,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.08,0.9,0.87,0.92,0.9,0.91,0.9,0.89,0.92,0.89,0.91,0.92,0.91,0.91,0.92,0.92,0.92,0.93,0.93,0.88,0.91,0.93,0.93,0.92,0.93,0.93,0.92,0.93,0.91,0.93,0.92,0.9,0.94,0.95,0.95,0.95,0.95,0.93,0.88,0.97,0.91,0.95,0.92,0.89,0.87,0.88,0.83,0.91,0.81,0.82,0.78,0.56,0.31,0.3,0.23,0.22,0.22,0.17,0.1,0.08,0.06,0.03,0.02,0.01,0.02,0.01,0.01,0.01,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0]};
  displayWave();
})();
