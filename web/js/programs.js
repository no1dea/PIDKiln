// Programs page — upload validation + download-all (STORE zip)

function ValidateSize(file) {
  var FileSize = file.files[0].size / 1024; // in KiB
  var Name = file.files[0].name;
  if (Name.length > 20) {
    alert("Program name cannot be longer then 20 characters. Sorry - soft filename limit");
    file.value = "";
  }
  if (FileSize > 10) {
    alert("Program file is too big - limit is 10 KiB !");
    file.value = "";
  }
}

/* CRC-32 (ISO 3309) for ZIP local/central headers */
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

/* Uncompressed (STORE) ZIP — no compression dependency */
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

function downloadAllPrograms() {
  var btn = document.getElementById("download_all_programs");
  if (btn) btn.disabled = true;

  fetch("/api/v1/programs", { credentials: "same-origin" })
    .then(function (res) {
      if (!res.ok) throw new Error("list " + res.status);
      return res.json();
    })
    .then(function (payload) {
      var list = (payload && payload.programs) || [];
      if (!list.length) {
        alert("No programs to download.");
        return null;
      }
      return Promise.all(
        list.map(function (p) {
          var file = p.file || p.name;
          return fetch("/programs/" + encodeURIComponent(file), {
            credentials: "same-origin",
          }).then(function (r) {
            if (!r.ok) throw new Error("fetch " + file + " " + r.status);
            return r.arrayBuffer().then(function (buf) {
              return { name: file, data: new Uint8Array(buf) };
            });
          });
        })
      );
    })
    .then(function (files) {
      if (!files) return;
      var zip = buildStoreZip(files);
      triggerDownload("programs.zip", zip, "application/zip");
    })
    .catch(function (err) {
      alert(err.message || "Download failed");
    })
    .then(function () {
      if (btn) btn.disabled = false;
    });
}

document.addEventListener("DOMContentLoaded", function () {
  var btn = document.getElementById("download_all_programs");
  if (btn) btn.addEventListener("click", downloadAllPrograms);
});
