const valuesUrl = "/PIDKiln_vars.json";
const layoutUrl = "/PIDKiln_dashboard.json";
const POLL_MS = 5000;

var program_status = 0;
var pollTimer = null;

/* Order matches the kiln default when /etc/dashboard.json is missing. */
var TILES = [
  { id: "elapsed", label: "Running time" },
  { id: "remain", label: "Time left" },
  { id: "progress", label: "Progress", wide: true },
  { id: "set", label: "Set", unit: "°C" },
  { id: "env", label: "Environment", unit: "°C" },
  { id: "case", label: "Housing", unit: "°C" },
  { id: "step", label: "Step", wide: true },
  { id: "state", label: "State" },
  { id: "name", label: "Program", wide: true },
  { id: "start", label: "Start", wide: true },
  { id: "eta", label: "ETA", wide: true },
  { id: "clock", label: "Current", wide: true },
  { id: "heat", label: "Heat", unit: "%" },
  { id: "ramp", label: "Ramp", unit: "°C/s" },
  { id: "fault", label: "Fault", wide: true },
  { id: "power", label: "Power", unit: "W" },
  { id: "energy", label: "Energy", unit: "Wh" },
];

var TILE_BY_ID = {};
var DEFAULT_IDS = [];
for (var ti = 0; ti < TILES.length; ti++) {
  TILE_BY_ID[TILES[ti].id] = TILES[ti];
  DEFAULT_IDS.push(TILES[ti].id);
}

var tileIds = DEFAULT_IDS.slice();
var layoutRev = null;
var layoutEpoch = 0;

var snap = {
  status: 0,
  now_ts: 0,
  start_ts: 0,
  eta_ts: 0,
  clientMs: 0,
  holdRemain: null,
  run_name: "",
  watts: null,
  wh: null,
  fields: {},
};

var STATE_NAMES = ["Idle", "Ready", "Running", "Paused", "Fault hold", "Aborted", "Ended", "Waiting"];

function setDisabled(id, disabled) {
  var el = document.getElementById(id);
  if (el) el.disabled = disabled;
}

function setButtonValue(id, value) {
  var el = document.getElementById(id);
  if (el) el.value = value;
}

function dis_all_bttn() {
  setDisabled("start_bttn", true);
  setDisabled("end_bttn", true);
  setDisabled("pause_bttn", true);
  setDisabled("abort_bttn", true);
}

function change_program_status(ns) {
  if (ns == 0) {
    dis_all_bttn();
  } else if (ns == 2 || ns == 6) {
    dis_all_bttn();
    setDisabled("pause_bttn", false);
    setDisabled("end_bttn", false);
    setDisabled("abort_bttn", false);
  } else if (ns == 3) {
    dis_all_bttn();
    setDisabled("start_bttn", false);
    setButtonValue("start_bttn", "Resume program");
    setDisabled("end_bttn", false);
    setDisabled("abort_bttn", false);
  } else {
    dis_all_bttn();
    setButtonValue("start_bttn", "Start program");
    setDisabled("start_bttn", false);
  }
  if (ns !== program_status && typeof window.pidkilnChartRefresh === "function") {
    window.pidkilnChartRefresh(true);
  }
  program_status = ns;
}

function setFieldValue(selector, value) {
  var el = document.querySelector(selector);
  if (!el) return;
  if ("value" in el && el.tagName !== "OUTPUT") {
    el.value = value;
  } else {
    el.textContent = value;
  }
}

function sanitizeIds(ids) {
  var out = [];
  var seen = {};
  if (!ids) return out;
  for (var i = 0; i < ids.length; i++) {
    var id = ids[i];
    if (!TILE_BY_ID[id] || seen[id]) continue;
    seen[id] = true;
    out.push(id);
  }
  return out;
}

function sameIds(a, b) {
  if (a.length !== b.length) return false;
  for (var i = 0; i < a.length; i++) {
    if (a[i] !== b[i]) return false;
  }
  return true;
}

function renderGrid(ids) {
  var grid = document.getElementById("metrics_grid");
  if (!grid) return;
  grid.textContent = "";
  for (var i = 0; i < ids.length; i++) {
    var meta = TILE_BY_ID[ids[i]];
    if (!meta) continue;
    var art = document.createElement("article");
    art.className = "metric-tile" + (meta.wide ? " tile-wide" : "");
    art.setAttribute("aria-label", meta.label);
    var h = document.createElement("h2");
    h.textContent = meta.label;
    var p = document.createElement("p");
    p.className = "metric-value";
    var out = document.createElement("output");
    out.id = "tile_" + meta.id;
    out.textContent = "—";
    p.appendChild(out);
    if (meta.unit) {
      var unit = document.createElement("span");
      unit.className = "unit";
      unit.textContent = " " + meta.unit;
      p.appendChild(unit);
    }
    art.appendChild(h);
    art.appendChild(p);
    if (meta.id === "progress") {
      var bar = document.createElement("div");
      bar.className = "metric-bar";
      bar.setAttribute("aria-hidden", "true");
      var span = document.createElement("span");
      span.id = "tile_progress_bar";
      bar.appendChild(span);
      art.appendChild(bar);
    }
    grid.appendChild(art);
  }
}

function applyLayout(ids) {
  var next = sanitizeIds(ids);
  if (!sameIds(next, tileIds) || !document.getElementById("metrics_grid").children.length) {
    tileIds = next;
    renderGrid(tileIds);
  } else {
    tileIds = next;
  }
  paintTiles();
}

function loadLayout() {
  var epoch = layoutEpoch;
  return fetch(layoutUrl, { credentials: "same-origin", cache: "no-store" })
    .then(function (res) {
      if (!res.ok) throw new Error("layout " + res.status);
      return res.json();
    })
    .then(function (data) {
      if (epoch !== layoutEpoch) return false;
      if (data && data.tiles) applyLayout(data.tiles);
      return true;
    })
    .catch(function () {
      return false;
    });
}

function postTiles(ids) {
  layoutEpoch++;
  var epoch = layoutEpoch;
  return fetch(layoutUrl, {
    method: "POST",
    credentials: "same-origin",
    cache: "no-store",
    headers: { "Content-Type": "application/x-www-form-urlencoded" },
    body: "tiles=" + encodeURIComponent(ids.join(",")),
  })
    .then(function (res) {
      if (!res.ok) throw new Error("save " + res.status);
      return res.json();
    })
    .then(function (data) {
      if (epoch !== layoutEpoch) return data;
      applyLayout(data && data.tiles ? data.tiles : ids);
      if (data && typeof data.layout_rev === "number") layoutRev = data.layout_rev;
      return data;
    });
}

function setCustomizeMessage(text, bad) {
  var el = document.getElementById("customize_msg");
  if (!el) return;
  el.textContent = text || "";
  el.className = "customize-msg" + (bad ? " bad" : "");
}

function setCustomizeBusy(busy) {
  var ids = ["customize_save", "customize_reset", "customize_cancel"];
  for (var i = 0; i < ids.length; i++) {
    var el = document.getElementById(ids[i]);
    if (el) el.disabled = busy;
  }
}

function updateMoveButtons() {
  var rows = document.querySelectorAll("#customize_list li");
  for (var i = 0; i < rows.length; i++) {
    var up = rows[i].querySelector("[data-move='-1']");
    var down = rows[i].querySelector("[data-move='1']");
    if (up) up.disabled = i === 0;
    if (down) down.disabled = i === rows.length - 1;
  }
}

function buildCustomize() {
  var list = document.getElementById("customize_list");
  if (!list) return;
  list.textContent = "";
  var seen = {};
  var order = tileIds.slice();
  for (var d = 0; d < DEFAULT_IDS.length; d++) {
    if (order.indexOf(DEFAULT_IDS[d]) < 0) order.push(DEFAULT_IDS[d]);
  }
  for (var i = 0; i < order.length; i++) {
    var id = order[i];
    if (seen[id] || !TILE_BY_ID[id]) continue;
    seen[id] = true;
    var meta = TILE_BY_ID[id];
    var li = document.createElement("li");
    li.className = "customize-row";
    li.dataset.id = id;
    var label = document.createElement("label");
    var box = document.createElement("input");
    box.type = "checkbox";
    box.checked = tileIds.indexOf(id) >= 0;
    label.appendChild(box);
    label.appendChild(document.createTextNode(meta.label));
    var up = document.createElement("button");
    up.type = "button";
    up.className = "btn";
    up.dataset.move = "-1";
    up.textContent = "Up";
    var down = document.createElement("button");
    down.type = "button";
    down.className = "btn";
    down.dataset.move = "1";
    down.textContent = "Down";
    li.appendChild(label);
    li.appendChild(up);
    li.appendChild(down);
    list.appendChild(li);
  }
  updateMoveButtons();
}

function draftIds() {
  var rows = document.querySelectorAll("#customize_list li");
  var ids = [];
  for (var i = 0; i < rows.length; i++) {
    var box = rows[i].querySelector("input[type='checkbox']");
    if (box && box.checked) ids.push(rows[i].dataset.id);
  }
  return ids;
}

function setCustomizeOpen(open) {
  var panel = document.getElementById("customize_panel");
  var btn = document.getElementById("customize_toggle");
  if (!panel || !btn) return;
  if (open) {
    buildCustomize();
    setCustomizeMessage("");
  }
  panel.hidden = !open;
  btn.setAttribute("aria-expanded", open ? "true" : "false");
}

function bindCustomize() {
  var toggle = document.getElementById("customize_toggle");
  var list = document.getElementById("customize_list");
  var save = document.getElementById("customize_save");
  var reset = document.getElementById("customize_reset");
  var cancel = document.getElementById("customize_cancel");
  if (toggle) {
    toggle.addEventListener("click", function () {
      var panel = document.getElementById("customize_panel");
      setCustomizeOpen(panel && panel.hidden);
    });
  }
  if (list) {
    list.addEventListener("click", function (ev) {
      var btn = ev.target.closest ? ev.target.closest("button") : null;
      if (!btn || !btn.dataset.move) return;
      var li = btn.parentNode;
      var dir = Number(btn.dataset.move);
      if (dir < 0 && li.previousElementSibling) {
        li.parentNode.insertBefore(li, li.previousElementSibling);
      } else if (dir > 0 && li.nextElementSibling) {
        li.parentNode.insertBefore(li.nextElementSibling, li);
      }
      updateMoveButtons();
    });
  }
  if (cancel) {
    cancel.addEventListener("click", function () {
      setCustomizeOpen(false);
    });
  }
  if (save) {
    save.addEventListener("click", function () {
      setCustomizeBusy(true);
      setCustomizeMessage("Saving…");
      postTiles(draftIds())
        .then(function () {
          setCustomizeMessage("Saved on the kiln.");
        })
        .catch(function () {
          setCustomizeMessage("Could not save the layout.", true);
        })
        .then(function () {
          setCustomizeBusy(false);
        });
    });
  }
  if (reset) {
    reset.addEventListener("click", function () {
      setCustomizeBusy(true);
      setCustomizeMessage("Saving…");
      postTiles(DEFAULT_IDS.slice())
        .then(function () {
          buildCustomize();
          setCustomizeMessage("Default layout saved on the kiln.");
        })
        .catch(function () {
          setCustomizeMessage("Could not save the layout.", true);
        })
        .then(function () {
          setCustomizeBusy(false);
        });
    });
  }
}

function pad2(n) {
  return n < 10 ? "0" + n : String(n);
}

function formatDuration(sec) {
  if (sec == null || !isFinite(sec)) return "—";
  sec = Math.max(0, Math.floor(sec));
  var h = Math.floor(sec / 3600);
  var m = Math.floor((sec % 3600) / 60);
  var s = sec % 60;
  return h + ":" + pad2(m) + ":" + pad2(s);
}

function kilnNow() {
  if (!snap.now_ts) return null;
  return snap.now_ts + Math.floor((Date.now() - snap.clientMs) / 1000);
}

function isLive(status) {
  return status === 2 || status === 3 || status === 4 || status === 7;
}

/* Pause, fault hold, and threshold: firmware holds the schedule and slides ETA. */
function isHoldRemain(status) {
  return status === 3 || status === 4 || status === 7;
}

function elapsedSeconds() {
  if (!snap.start_ts) return null;
  if (isLive(snap.status)) {
    var now = kilnNow();
    if (now == null) return null;
    return Math.max(0, now - snap.start_ts);
  }
  if ((snap.status === 5 || snap.status === 6) && snap.eta_ts)
    return Math.max(0, snap.eta_ts - snap.start_ts);
  return null;
}

function remainSeconds() {
  if (!snap.start_ts || !snap.eta_ts) return null;
  if (!isLive(snap.status)) {
    if (snap.status === 5 || snap.status === 6) return 0;
    return null;
  }
  if (isHoldRemain(snap.status)) return snap.holdRemain;
  var now = kilnNow();
  if (now == null) return null;
  return Math.max(0, snap.eta_ts - now);
}

function progressPct() {
  var elapsed = elapsedSeconds();
  var remain = remainSeconds();
  if (elapsed == null || remain == null) return null;
  var total = elapsed + remain;
  if (total <= 0) return elapsed > 0 ? 100 : 0;
  return Math.max(0, Math.min(100, (elapsed / total) * 100));
}

function fieldText(htmlId) {
  var v = snap.fields[htmlId];
  if (v == null || v === "") return "—";
  return String(v);
}

function setTile(id, text) {
  var el = document.getElementById("tile_" + id);
  if (el) el.textContent = text;
}

function stateLabel() {
  if (snap.status === 2) {
    var step = snap.fields["#step"] || "";
    if (step.indexOf("Dwell") >= 0) return "Dwell";
    return "Running";
  }
  if (snap.status >= 0 && snap.status < STATE_NAMES.length) return STATE_NAMES[snap.status];
  return "—";
}

function paintTiles() {
  setTile("elapsed", formatDuration(elapsedSeconds()));
  setTile("remain", formatDuration(remainSeconds()));
  var pct = progressPct();
  setTile("progress", pct == null ? "—" : Math.round(pct) + "%");
  var bar = document.getElementById("tile_progress_bar");
  if (bar) bar.style.width = (pct == null ? 0 : pct) + "%";
  setTile("set", fieldText("#set_temp"));
  setTile("env", fieldText("#env_temp"));
  setTile("case", fieldText("#case_temp"));
  setTile("step", fieldText("#step"));
  setTile("state", stateLabel());
  setTile("name", snap.run_name ? snap.run_name : "—");
  setTile("start", fieldText("#prog_start"));
  setTile("eta", fieldText("#prog_end"));
  setTile("clock", fieldText("#curr_time"));
  setTile("heat", fieldText("#heat_time"));
  setTile("ramp", fieldText("#temp_change"));
  setTile("fault", fieldText("#prog_error"));
  setTile("power", snap.watts == null || !isFinite(snap.watts) ? "—" : String(Math.round(snap.watts)));
  setTile("energy", snap.wh == null || !isFinite(snap.wh) ? "—" : snap.wh.toFixed(2));
}

var activitySeq = 0;

function appendActivity(lines) {
  var el = document.getElementById("activity_log");
  if (!el || !lines || !lines.length) return;
  var pinned = el.scrollHeight - el.scrollTop - el.clientHeight < 24;
  var text = lines.join("\n");
  el.textContent = el.textContent ? el.textContent + "\n" + text : text;
  if (pinned) el.scrollTop = el.scrollHeight;
}

function pollActivity() {
  return fetch("/PIDKiln_activity.json?since=" + activitySeq, {
    credentials: "same-origin",
    cache: "no-store",
  })
    .then(function (res) {
      if (!res.ok) throw new Error("activity " + res.status);
      return res.json();
    })
    .then(function (data) {
      if (data && data.lines) appendActivity(data.lines);
      if (data && typeof data.seq === "number") activitySeq = data.seq;
    })
    .catch(function () {});
}

function takeSnapshot(data) {
  snap.status = Number(data.program_status);
  if (!isFinite(snap.status)) snap.status = 0;
  snap.now_ts = Number(data.now_ts) || 0;
  snap.start_ts = Number(data.start_ts) || 0;
  snap.eta_ts = Number(data.eta_ts) || 0;
  snap.clientMs = Date.now();
  snap.run_name = data.run_name ? String(data.run_name) : "";
  snap.watts = data.watts == null ? null : Number(data.watts);
  snap.wh = data.wh == null ? null : Number(data.wh);
  snap.fields = {};
  if (data.pidkiln && data.pidkiln.forEach) {
    data.pidkiln.forEach(function (el) {
      snap.fields[el.html_id] = el.value;
      setFieldValue(el.html_id, el.value);
    });
  }
  if (isHoldRemain(snap.status) && snap.now_ts && snap.eta_ts)
    snap.holdRemain = Math.max(0, snap.eta_ts - snap.now_ts);
  else snap.holdRemain = null;
}

function executeQuery() {
  fetch(valuesUrl, { credentials: "same-origin", cache: "no-store" })
    .then(function (res) {
      if (!res.ok) throw new Error("status " + res.status);
      return res.json();
    })
    .then(function (data) {
      if (data.program_status != program_status) {
        change_program_status(data.program_status);
      }
      takeSnapshot(data);
      paintTiles();
      var layoutDone = Promise.resolve();
      if (typeof data.layout_rev === "number" && data.layout_rev !== layoutRev) {
        var rev = data.layout_rev;
        var epoch = layoutEpoch;
        layoutDone = loadLayout().then(function (ok) {
          if (ok && epoch === layoutEpoch) layoutRev = rev;
        });
      }
      return layoutDone.then(function () {
        return pollActivity();
      });
    })
    .catch(function (err) {
      /* keep last values; retry on next poll */
      if (typeof console !== "undefined" && console.warn) {
        console.warn("[PIDKiln status]", err && err.message ? err.message : err);
      }
    })
    .then(function () {
      pollTimer = setTimeout(executeQuery, POLL_MS);
    });
}

change_program_status(1);
renderGrid(tileIds);

if (document.readyState === "loading") {
  document.addEventListener("DOMContentLoaded", function () {
    bindCustomize();
    executeQuery();
  });
} else {
  bindCustomize();
  executeQuery();
}

setInterval(paintTiles, 1000);
