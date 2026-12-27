(() => {
  "use strict";

  const root = document.documentElement;
  const buttons = [...document.querySelectorAll("button")].filter(button => button.hasAttribute("data-era"));
  const frames = [...document.querySelectorAll(".compare, .plate")];
  if (!buttons.length || !frames.length) return;

  const labels = Object.fromEntries(buttons.map(button => [
    button.dataset.era, button.textContent.trim()
  ]));
  const percent = new Intl.NumberFormat(root.lang, {style: "percent"});
  const reducedMotion = window.matchMedia("(prefers-reduced-motion: reduce)");
  let wipeTimer;

  function position(frame, range, original) {
    frame.style.setProperty("--cut", (100 - original) + "%");
    if (!range) return;

    range.value = String(original);
    let description;
    if (original === 100) description = labels["1997"];
    else if (original === 0) description = labels.hd;
    else description = [
      labels["1997"] + " " + percent.format(original / 100),
      labels.hd + " " + percent.format((100 - original) / 100)
    ].join(" / ");
    range.setAttribute("aria-valuetext", description);
  }

  for (const frame of frames) {
    const range = frame.querySelector('input[type="range"]');
    if (!(range instanceof HTMLInputElement)) continue;
    position(frame, range, range.valueAsNumber);
    range.addEventListener("input", () => {
      frame.classList.remove("wiping");
      position(frame, range, range.valueAsNumber);
    });
  }

  for (const button of buttons) {
    button.addEventListener("click", () => {
      const era = button.dataset.era;
      root.dataset.era = era;
      for (const option of buttons) {
        option.setAttribute("aria-pressed", String(option.dataset.era === era));
      }
      window.clearTimeout(wipeTimer);
      for (const frame of frames) {
        frame.classList.toggle("wiping", !reducedMotion.matches);
        position(frame, frame.querySelector('input[type="range"]'), era === "1997" ? 100 : 0);
      }
      if (!reducedMotion.matches) {
        wipeTimer = window.setTimeout(() => {
          for (const frame of frames) frame.classList.remove("wiping");
        }, 560);
      }
    });
  }

  root.dataset.era = "hd";
  root.classList.add("interactive");
})();
