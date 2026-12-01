/* Per-run viewer — parse .log + .csv, table + uPlot chart */
(function () {
  function qs(name) {
    return new URLSearchParams(location.search).get(name);
  }

  function parseCsv(text) {
    var lines = text.replace(/\r\n/g, "\n").replace(/\r/g, "\n").split("\n");
    var rows = [];
    for (var i = 0; i < lines.length; i++) {
      var line = lines[i].trim();
      if (!line) continue;
      rows.push(line.split(","));
    }
    return rows;
  }

  /** "YYYY-MM-DD HH:MM:SS" → unix seconds (local interpretation via Date) */
  function parseDateCell(s) {
    if (!s) return NaN;
    var m = /^(\d{4})-(\d{2})-(\d{2})[ T](\d{2}):(\d{2}):(\d{2})$/.exec(s.trim());
    if (m) {
      return Math.floor(
        new Date(
          +m[1],
          +m[2] - 1,
          +m[3],
          +m[4],
          +m[5],
          +m[6]
        ).getTime() / 1000
      );
    }
    var n = Number(s);
    return isFinite(n) ? n : NaN;
  }

  function stroke(color, width) {
    return { stroke: color, width: width || 2, spanGaps: true };
  }

  function renderChart(host, header, rows) {
    if (!host || typeof uPlot === "undefined") return;
    var iDate = header.indexOf("Date");
    var iTemp = header.indexOf("Temperature");
    var iHouse = header.indexOf("Housing");
    var iEnergy = header.indexOf("Energy");
    if (iDate < 0 || iTemp < 0) {
      host.textContent = "CSV missing Date/Temperature columns.";
      return;
    }

    var xs = [];
    var kiln = [];
    var housing = [];
    var energy = [];
    for (var r = 0; r < rows.length; r++) {
      var row = rows[r];
      var t = parseDateCell(row[iDate]);
      if (!isFinite(t)) continue;
      xs.push(t);
      kiln.push(+row[iTemp]);
      housing.push(iHouse >= 0 ? +row[iHouse] : null);
      if (iEnergy >= 0) energy.push(+row[iEnergy]);
    }
    if (!xs.length) {
      host.textContent = "No CSV samples to plot.";
      return;
    }

    var series = [
      {},
      Object.assign({ label: "Kiln", scale: "C" }, stroke("#e87878")),
      Object.assign({ label: "Housing", scale: "C" }, stroke("#d4a05a"))
    ];
    var data = [xs, kiln, housing];
    var axes = [
      {
        stroke: "#9aa0a8",
        grid: { stroke: "rgba(61,68,80,0.9)" },
        ticks: { stroke: "#3d4450" }
      },
      {
        scale: "C",
        stroke: "#9aa0a8",
        grid: { stroke: "rgba(61,68,80,0.9)" },
        ticks: { stroke: "#3d4450" }
      }
    ];
    var scales = { x: { time: true }, C: { auto: true } };
    if (iEnergy >= 0) {
      series.push(Object.assign({ label: "Energy", scale: "W" }, stroke("#7fa0c0", 1)));
      data.push(energy);
      axes.push({
        scale: "W",
        side: 1,
        stroke: "#9aa0a8",
        grid: { show: false },
        ticks: { stroke: "#3d4450" }
      });
      scales.W = { auto: true };
    }

    host.innerHTML = "";
    new uPlot(
      {
        width: Math.max(host.clientWidth || (host.parentElement && host.parentElement.clientWidth) || 600, 280),
        height: Math.max(Math.min(Math.round((host.clientWidth || 600) * 0.4), 320), 180),
        series: series,
        axes: axes,
        scales: scales,
        legend: { show: true }
      },
      data,
      host
    );
  }

  function fillTable(table, header, rows) {
    var thead = table.querySelector("thead");
    var tbody = table.querySelector("tbody");
    thead.innerHTML = "";
    tbody.innerHTML = "";
    var tr = document.createElement("tr");
    header.forEach(function (h) {
      var th = document.createElement("th");
      th.scope = "col";
      th.textContent = h;
      tr.appendChild(th);
    });
    thead.appendChild(tr);
    var max = Math.min(rows.length, 2000);
    for (var i = 0; i < max; i++) {
      var row = rows[i];
      var r = document.createElement("tr");
      for (var c = 0; c < header.length; c++) {
        var td = document.createElement("td");
        td.textContent = row[c] != null ? row[c] : "";
        r.appendChild(td);
      }
      tbody.appendChild(r);
    }
  }

  function showError(msg) {
    var el = document.getElementById("run_error");
    if (!el) return;
    el.hidden = false;
    el.textContent = msg;
  }

  document.addEventListener("DOMContentLoaded", function () {
    var stem = qs("run");
    if (!stem) {
      showError("Missing run parameter.");
      return;
    }

    document.title = "PIDKiln — " + stem;
    var title = document.getElementById("run_title");
    if (title) title.textContent = stem;

    var dl = document.getElementById("run_download");
    if (dl) {
      dl.classList.add("run-download");
      dl.setAttribute("data-stem", stem);
    }
    var del = document.getElementById("run_delete");
    if (del) del.href = "/delete.html?run_name=" + encodeURIComponent(stem);

    var logEl = document.getElementById("run_log");
    var table = document.getElementById("run_csv_table");
    var chartHost = document.getElementById("RunChart");

    Promise.all([
      fetch("/runs/" + encodeURIComponent(stem + ".log"), { credentials: "same-origin" }).then(
        function (r) {
          if (r.status === 404) return "";
          if (!r.ok) throw new Error("log " + r.status);
          return r.text();
        }
      ),
      fetch("/runs/" + encodeURIComponent(stem + ".csv"), { credentials: "same-origin" }).then(
        function (r) {
          if (r.status === 404) return "";
          if (!r.ok) throw new Error("csv " + r.status);
          return r.text();
        }
      )
    ])
      .then(function (parts) {
        var logText = parts[0];
        var csvText = parts[1];
        if (!logText && !csvText) {
          showError("Run files not found.");
          return;
        }
        if (logEl) logEl.textContent = logText || "(no .log file)";
        if (!csvText) {
          if (chartHost) chartHost.textContent = "No CSV for this run.";
          return;
        }
        var parsed = parseCsv(csvText);
        if (parsed.length < 2) {
          if (chartHost) chartHost.textContent = "CSV has no data rows.";
          return;
        }
        var header = parsed[0];
        var rows = parsed.slice(1);
        if (table) fillTable(table, header, rows);
        renderChart(chartHost, header, rows);
      })
      .catch(function (err) {
        showError(err.message || "Failed to load run");
      });
  });
})();
