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
    let running = false, cut = true, yaw = -.42, pitch = .105, point, last = 0;
    if (!lab.initLab(surface.clientWidth, surface.clientHeight)) return;

    run.onclick = () => {
        running = !running;
        run.textContent = running ? "Stop" : "Start";
    };
    document.querySelector("#cut").onclick = () => { cut = !cut; point = null; };
    part.onchange = mode.onchange = () => { point = null; };
    surface.onpointerdown = e => surface.setPointerCapture(e.pointerId);
    surface.onpointermove = e => {
        if (surface.hasPointerCapture(e.pointerId)) {
            yaw -= .009 * e.movementX;
            pitch = Math.max(-.265, Math.min(.265, pitch + .006 * e.movementY));
            point = null;
        } else {
            point = lab.pick(e.offsetX / surface.clientWidth, e.offsetY / surface.clientHeight);
        }
    };
    new ResizeObserver(() => lab.resizeLab(surface.clientWidth, surface.clientHeight)).observe(surface);
    function draw(now) {
        requestAnimationFrame(draw);
        if (now - last < 32) return;
        if (cut) yaw = Math.max(-1.18, Math.min(1.18, yaw));
        lab.configure(mode.selectedIndex, part.selectedIndex, cut, dust.valueAsNumber, yaw, pitch);
        lab.frame((now - last) / 1000, running, false);
        last = now;
        const p = point || lab.probe(part.selectedIndex);
        const m = lab.reading(p.x, p.y, p.z, p.bypass, p.part);
        output.textContent = Math.round(m.temperature) + " K · " + m.pressure.toFixed(2) + " bar · " +
            Math.round(m.velocity) + " m/s · " + m.massFlow.toFixed(1) + " kg/s · " +
            m.force.toFixed(2) + " N on 1 cm² · " + dust.value + " mg/m³";
    }
    requestAnimationFrame(draw);
}

if (window === window.top) standalone();
