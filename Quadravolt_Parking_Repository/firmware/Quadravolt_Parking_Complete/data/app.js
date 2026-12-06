// Shared by the visitor and admin pages. Pages only SHOW data; the ESP32 decides.
const $ = id => document.getElementById(id);
const esc = x => String(x ?? "").replace(/[&<>"']/g, c => ({"&":"&amp;","<":"&lt;",">":"&gt;",'"':"&quot;","'":"&#39;"}[c]));
async function api(path, opts = {}) {
  const r = await fetch(path, opts);
  const d = await r.json().catch(() => ({}));
  if (!r.ok || d.success === false) { const e = Error(d.message || "Request failed"); e.code = r.status; throw e; }
  return d;
}
const post = (path, data, headers = {}) => api(path, {method: "POST", headers, body: new URLSearchParams(data)});

// 2D map. Change these positions to match your physical model.
const POS = {P1: [110, 15], P2: [330, 15], P3: [110, 215], P4: [330, 215]};
const LOOK = {FREE: ["#2fbf8a", "FREE"], OCCUPIED: ["#ef5b67", "OCCUPIED"], RESERVED: ["#f2bd3d", "RESERVED"],
  ALLOCATED_TO_WALKIN: ["#5aa9e6", "WALK-IN"], SENSOR_FAULT: ["#6b7280", "FAULT"]};

function drawMap(s, mine) {
  let h = '<rect x="0" y="125" width="560" height="75" fill="#475569"/>' +
    '<path d="M0 162H560" stroke="#fff" stroke-width="2" stroke-dasharray="14 10"/>';
  const gate = (x, label, angle, state) => {
    h += `<line x1="${x}" y1="197" x2="${x}" y2="129" stroke="#ff7a45" stroke-width="7" transform="rotate(${angle * (x < 280 ? 1 : -1)} ${x} 197)"/>` +
      `<text x="${x < 280 ? 45 : 515}" y="230">${label}</text><text x="${x < 280 ? 45 : 515}" y="250">${esc(state)}</text>`;
  };
  gate(60, "ENTRY", s.entryAngle, s.entryGate);
  gate(500, "EXIT", s.exitAngle, s.exitGate);
  if (s.carAtEntry) h += '<rect x="8" y="150" width="42" height="24" rx="6" fill="#fff"/>';
  if (s.carAtExit) h += '<rect x="510" y="150" width="42" height="24" rx="6" fill="#fff"/>';
  for (const sl of s.slots) {
    const [x, y] = POS[sl.name], [color, label] = LOOK[sl.state];
    h += `<rect x="${x}" y="${y}" width="120" height="100" rx="8" fill="${color}" stroke="${sl.name === mine ? "#fff" : "#0b1424"}" stroke-width="${sl.name === mine ? 7 : 2}"/>`;
    if (sl.state === "OCCUPIED") h += `<rect x="${x + 35}" y="${y + 56}" width="50" height="32" rx="9" fill="#111827"/>`;
    h += `<text class="dark" x="${x + 60}" y="${y + 25}">${sl.name}${sl.name === mine ? " ★ YOURS" : ""}</text><text class="dark" x="${x + 60}" y="${y + 47}">${label}</text>`;
    if (sl.wrong) h += `<rect class="fast" x="${x - 5}" y="${y - 5}" width="130" height="110" rx="10" fill="none" stroke="#ff1744" stroke-width="7"/><text x="${x + 60}" y="${y + 80}">WRONG CAR</text>`;
  }
  if (mine && POS[mine]) {
    const [x, y] = POS[mine];
    h += `<path d="M60 162 H${x + 60} V${y < 100 ? 117 : 213}" fill="none" stroke="#fff" stroke-width="5" stroke-dasharray="9 7"/>`;
  }
  $("map").innerHTML = h;
}
