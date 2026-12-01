// Runs page — per-run and download-all ZIP (STORE)

function crc32(buf) {
  var table = crc32._t;
  if (!table) {
    table = new Uint32Array(256);
    for (var n = 0; n < 256; n++) {
      var c = n;
      for (var k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
      table[n] = c >>> 0;
    }
    crc32._t = table;
  }
  var crc = 0xffffffff;
  for (var i = 0; i < buf.length; i++) crc = table[(crc ^ buf[i]) & 0xff] ^ (crc >>> 8);
  return (crc ^ 0xffffffff) >>> 0;
}

function u16(n) {
  return [n & 0xff, (n >>> 8) & 0xff];
}

function u32(n) {
  return [n & 0xff, (n >>> 8) & 0xff, (n >>> 16) & 0xff, (n >>> 24) & 0xff];
}

function concatBytes(parts) {
  var len = 0;
  for (var i = 0; i < parts.length; i++) len += parts[i].length;
  var out = new Uint8Array(len);
  var o = 0;
  for (var j = 0; j < parts.length; j++) {
    out.set(parts[j], o);
    o += parts[j].length;
  }
  return out;
}

function buildStoreZip(files) {
  var localParts = [];
  var centralParts = [];
  var offset = 0;
  var encoder = new TextEncoder();

  for (var i = 0; i < files.length; i++) {
    var nameBytes = encoder.encode(files[i].name);
    var data =
      files[i].data instanceof Uint8Array ? files[i].data : new Uint8Array(files[i].data);
    var crc = crc32(data);
    var localHeader = concatBytes([
      new Uint8Array([0x50, 0x4b, 0x03, 0x04]),
      new Uint8Array(u16(20)),
      new Uint8Array(u16(0)),
      new Uint8Array(u16(0)),
      new Uint8Array(u16(0)),
      new Uint8Array(u16(0)),
      new Uint8Array(u32(crc)),
      new Uint8Array(u32(data.length)),
      new Uint8Array(u32(data.length)),
      new Uint8Array(u16(nameBytes.length)),
      new Uint8Array(u16(0)),
      nameBytes,
    ]);
    localParts.push(localHeader, data);

    var central = concatBytes([
      new Uint8Array([0x50, 0x4b, 0x01, 0x02]),
      new Uint8Array(u16(20)),
      new Uint8Array(u16(20)),
      new Uint8Array(u16(0)),
      new Uint8Array(u16(0)),
      new Uint8Array(u16(0)),
      new Uint8Array(u16(0)),
      new Uint8Array(u32(crc)),
      new Uint8Array(u32(data.length)),
      new Uint8Array(u32(data.length)),
      new Uint8Array(u16(nameBytes.length)),
      new Uint8Array(u16(0)),
      new Uint8Array(u16(0)),
      new Uint8Array(u16(0)),
      new Uint8Array(u16(0)),
      new Uint8Array(u32(0)),
      new Uint8Array(u32(offset)),
      nameBytes,
    ]);
    centralParts.push(central);
    offset += localHeader.length + data.length;
  }

  var centralDir = concatBytes(centralParts);
  var end = concatBytes([
    new Uint8Array([0x50, 0x4b, 0x05, 0x06]),
    new Uint8Array(u16(0)),
    new Uint8Array(u16(0)),
    new Uint8Array(u16(files.length)),
    new Uint8Array(u16(files.length)),
    new Uint8Array(u32(centralDir.length)),
    new Uint8Array(u32(offset)),
    new Uint8Array(u16(0)),
  ]);

  return concatBytes(localParts.concat([centralDir, end]));
}

function triggerDownload(filename, bytes, mime) {
  var blob = new Blob([bytes], { type: mime || "application/octet-stream" });
  var url = URL.createObjectURL(blob);
  var a = document.createElement("a");
  a.href = url;
  a.download = filename;
  document.body.appendChild(a);
  a.click();
  a.remove();
  setTimeout(function () {
    URL.revokeObjectURL(url);
  }, 1000);
}

function fetchRunFile(stem, ext) {
  var name = stem + ext;
  return fetch("/runs/" + encodeURIComponent(name), { credentials: "same-origin" }).then(
    function (r) {
      if (r.status === 404) return null;
      if (!r.ok) throw new Error("fetch " + name + " " + r.status);
      return r.arrayBuffer().then(function (buf) {
        return { name: name, data: new Uint8Array(buf) };
      });
    }
  );
}

function downloadRunStem(stem) {
  return Promise.all([fetchRunFile(stem, ".csv"), fetchRunFile(stem, ".log")]).then(
    function (parts) {
      var files = parts.filter(Boolean);
      if (!files.length) {
        alert("No files for this run.");
        return;
      }
      var zip = buildStoreZip(files);
      triggerDownload(stem + ".zip", zip, "application/zip");
    }
  );
}

function downloadAllRuns() {
  var btn = document.getElementById("download_all_runs");
  if (btn) btn.disabled = true;

  fetch("/api/v1/runs", { credentials: "same-origin" })
    .then(function (res) {
      if (!res.ok) throw new Error("list " + res.status);
      return res.json();
    })
    .then(function (payload) {
      var list = (payload && payload.runs) || [];
      if (!list.length) {
        alert("No runs to download.");
        return null;
      }
      var fetches = [];
      list.forEach(function (run) {
        var stem = run.stem;
        if (run.csv !== false) fetches.push(fetchRunFile(stem, ".csv"));
        if (run.log !== false) fetches.push(fetchRunFile(stem, ".log"));
      });
      return Promise.all(fetches);
    })
    .then(function (parts) {
      if (!parts) return;
      var files = parts.filter(Boolean);
      if (!files.length) {
        alert("No run files found.");
        return;
      }
      var zip = buildStoreZip(files);
      triggerDownload("runs.zip", zip, "application/zip");
    })
    .catch(function (err) {
      alert(err.message || "Download failed");
    })
    .then(function () {
      if (btn) btn.disabled = false;
    });
}

document.addEventListener("DOMContentLoaded", function () {
  var btn = document.getElementById("download_all_runs");
  if (btn) btn.addEventListener("click", downloadAllRuns);

  document.body.addEventListener("click", function (e) {
    var t = e.target;
    if (!t || !t.classList || !t.classList.contains("run-download")) return;
    e.preventDefault();
    var stem = t.getAttribute("data-stem");
    if (!stem) return;
    t.setAttribute("aria-busy", "true");
    downloadRunStem(stem)
      .catch(function (err) {
        alert(err.message || "Download failed");
      })
      .then(function () {
        t.removeAttribute("aria-busy");
      });
  });
});
