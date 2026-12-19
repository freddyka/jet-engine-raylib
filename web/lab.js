const surface = document.querySelector("canvas");
window.turbofan = createTurbofan({canvas: surface});

// ohne portfolio gibt es eine kleine eigene bedienleiste
async function standalone() {
    const lab = await window.turbofan;
    document.querySelector("section").hidden = false;
    const run = document.querySelector("#start");
    const [mode, part] = document.querySelectorAll("select");
    const dust = document.querySelector("input");
    const output = document.querySelector("output");
    const cutButton = document.querySelector("#cut");
    const release = document.querySelector("#release");
    const forceControls = document.querySelector("#forces");
    const areas = forceControls.querySelectorAll("button");
    const reduced = matchMedia("(prefers-reduced-motion: reduce)");
    let running = false, cut = true, yaw = -.42, pitch = .105, last = 0;
    let area = 1, hover = null, pinned = null, drag = null;
    if (!lab.initLab(surface.clientWidth, surface.clientHeight)) {
        output.textContent = "The engine needs WebGL 2. Try a browser with hardware acceleration enabled.";
        return;
    }

    function clearProbe() {
        hover = pinned = null;
        release.hidden = true;
    }

    function updateView() {
        const forces = mode.selectedIndex === 3;
        forceControls.hidden = !forces;
        document.querySelector("#explanation").hidden = !forces;
        cutButton.disabled = forces;
        cutButton.setAttribute("aria-pressed", forces || cut);
        clearProbe();
    }
    updateView();

    run.onclick = () => {
        running = !running;
        run.textContent = running ? "Stop" : "Start";
    };
    cutButton.onclick = () => { cut = !cut; updateView(); };
    part.onchange = mode.onchange = updateView;
    release.onclick = clearProbe;
    for (const button of areas) {
        button.onclick = () => {
            area = Number(button.value);
            for (const item of areas) item.setAttribute("aria-pressed", item === button);
        };
    }

    function pick(e) {
        return lab.pick(e.offsetX / surface.clientWidth, e.offsetY / surface.clientHeight);
    }
    surface.onpointerdown = e => {
        if (!e.isPrimary || e.button !== 0) return;
        surface.setPointerCapture(e.pointerId);
        drag = {x:e.clientX, y:e.clientY, moved:false};
    };
    surface.onpointermove = e => {
        if (!e.isPrimary) return;
        if (!drag) {
            if (!pinned) hover = pick(e);
            return;
        }
        const dx = e.clientX - drag.x, dy = e.clientY - drag.y;
        if (!drag.moved && Math.hypot(dx, dy) < 4) return;
        yaw -= .009 * dx;
        pitch = Math.max(-.265, Math.min(.265, pitch + .006 * dy));
        drag = {x:e.clientX, y:e.clientY, moved:true};
        hover = null;
    };
    surface.onpointerup = e => {
        if (!e.isPrimary || !drag) return;
        if (!drag.moved) {
            pinned = pick(e);
            hover = null;
            release.hidden = !pinned;
        }
        drag = null;
    };
    surface.onlostpointercapture = e => { if (e.isPrimary) drag = null; };
    surface.onpointerleave = () => { hover = null; };
    surface.onkeydown = e => {
        if (e.key === "Escape") clearProbe();
        if (["1", "2", "3", "4"].includes(e.key)) {
            mode.selectedIndex = Number(e.key) - 1;
            updateView();
        }
    };
    new ResizeObserver(() => lab.resizeLab(surface.clientWidth, surface.clientHeight)).observe(surface);
    function draw(now) {
        requestAnimationFrame(draw);
        if (now - last < 32) return;
        const forces = mode.selectedIndex === 3;
        if (cut || forces) yaw = Math.max(-1.18, Math.min(1.18, yaw));
        lab.configure(mode.selectedIndex, part.selectedIndex, cut || forces, dust.valueAsNumber, yaw, pitch);
        const station = forces && part.selectedIndex === 0 ? 2 : part.selectedIndex;
        const p = pinned || hover || lab.probe(station);
        if (forces) lab.setProbe(p.x, p.y, p.z, p.bypass, p.part, area);
        lab.frame((now - last) / 1000, running, reduced.matches);
        last = now;
        const m = lab.reading(p.x, p.y, p.z, p.bypass, p.part);
        const load = forces
            ? lab.loadForce(m.dynamicPressure, area).toFixed(3) + " N each · " +
                (m.dynamicPressure / 1000).toFixed(2) + " kPa dynamic pressure"
            : m.force.toFixed(3) + " N on 1 cm²";
        const reading = load + " · " + Math.round(m.temperature) + " K · " + m.pressure.toFixed(2) + " bar · " +
            Math.round(m.velocity) + " m/s · " + m.massFlow.toFixed(1) + " kg/s · " +
            dust.value + " mg/m³";
        if (output.textContent !== reading) output.textContent = reading;
    }
    requestAnimationFrame(draw);
}

if (window === window.top) standalone();
