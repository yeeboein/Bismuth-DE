// SPDX-License-Identifier: GPL-3.0-or-later
// Asks the shell whether a new window belongs to a project that is opening, and puts it where it was.

workspace.windowAdded.connect(w => {
    if (!w || !w.normalWindow || w.transient || w.skipTaskbar) return;
    callDBus("org.bismuth.Shell", "/Projects", "org.bismuth.Projects", "claim", String(w.desktopFileName || w.resourceClass), w.pid, answer => {
        if (!answer || w.deleted) return;
        const p = JSON.parse(answer);
        const desktop = workspace.desktops.find(d => String(d.id) === p.desktop);
        if (!desktop) return;
        w.desktops = [desktop];
        const put = () => {
            if (w.deleted) return;
            if (p.maximized && w.maximizable) { w.setMaximize(true, true); return; }
            if (!p.rect || !p.rect.length) return;
            const a = workspace.clientArea(KWin.MaximizeArea, w.output, desktop);
            w.frameGeometry = { x: a.x + p.rect[0] * a.width, y: a.y + p.rect[1] * a.height, width: Math.max(80, p.rect[2] * a.width), height: Math.max(60, p.rect[3] * a.height) };
        };
        put();
        // Some apps go back to a size of their own a moment after opening, so look again a few times.
        let held = false;
        w.interactiveMoveResizeStarted.connect(() => { held = true; });
        [200, 600, 1500].forEach((ms, i) => {
            const again = new QTimer();
            again.singleShot = true;
            again.interval = ms;
            again.timeout.connect(() => {
                if (held || w.deleted) return;
                put();
                if (i === 0 && p.minimized) w.minimized = true;
            });
            again.start();
        });
    });
});

let known = workspace.desktops.map(d => String(d.id));
function where(removed) {
    callDBus("org.bismuth.Shell", "/Projects", "org.bismuth.Projects", "report", "desktop", JSON.stringify({ desktop: String(workspace.currentDesktop.id), removed: removed || "" }));
}
workspace.currentDesktopChanged.connect(() => where());
workspace.desktopsChanged.connect(() => {
    const now = workspace.desktops.map(d => String(d.id));
    known.filter(d => !now.includes(d)).forEach(where);
    known = now;
});
