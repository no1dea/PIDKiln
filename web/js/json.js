const valuesUrl = "/PIDKiln_vars.json";
const POLL_MS = 5000;

var program_status = 0;
var pollTimer = null;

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
      if (data.pidkiln && data.pidkiln.forEach) {
        data.pidkiln.forEach(function (el) {
          setFieldValue(el.html_id, el.value);
        });
      }
      return pollActivity();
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

if (document.readyState === "loading") {
  document.addEventListener("DOMContentLoaded", executeQuery);
} else {
  executeQuery();
}
