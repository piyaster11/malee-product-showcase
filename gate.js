/* Client-side showcase gate.
   Compares SHA-256(password) with MALEE_GATE_HASH from index.html.
   The plaintext password is never stored. */
(function (factory) {
  var api = factory();
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
  if (typeof document !== 'undefined') api.mount();
})(function () {
  'use strict';

  function utf8Bytes(str) {
    var s = unescape(encodeURIComponent(String(str)));
    var out = new Uint8Array(s.length);
    for (var i = 0; i < s.length; i++) out[i] = s.charCodeAt(i);
    return out;
  }

  function bufToHex(buf) {
    var bytes = buf instanceof Uint8Array ? buf : new Uint8Array(buf);
    var hex = '';
    for (var i = 0; i < bytes.length; i++) hex += bytes[i].toString(16).padStart(2, '0');
    return hex;
  }

  // Pure JS SHA-256 for contexts where crypto.subtle is missing (non-HTTPS preview).
  function sha256Fallback(bytes) {
    var K = new Uint32Array([
      0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
      0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
      0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
      0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
      0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
      0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
      0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
      0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
    ]);
    var H = new Uint32Array([
      0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
      0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19
    ]);
    var src = bytes instanceof Uint8Array ? bytes : new Uint8Array(bytes);
    var n = src.length;
    var bitLen = n * 8;
    var padLen = Math.ceil((n + 9) / 64) * 64;
    var buf = new Uint8Array(padLen);
    buf.set(src);
    buf[n] = 0x80;
    var view = new DataView(buf.buffer);
    view.setUint32(padLen - 8, Math.floor(bitLen / 0x100000000), false);
    view.setUint32(padLen - 4, bitLen >>> 0, false);

    var W = new Uint32Array(64);
    function rotr(x, s) { return ((x >>> s) | (x << (32 - s))) >>> 0; }

    for (var i = 0; i < padLen; i += 64) {
      var t;
      for (t = 0; t < 16; t++) W[t] = view.getUint32(i + t * 4, false);
      for (t = 16; t < 64; t++) {
        var s0 = rotr(W[t - 15], 7) ^ rotr(W[t - 15], 18) ^ (W[t - 15] >>> 3);
        var s1 = rotr(W[t - 2], 17) ^ rotr(W[t - 2], 19) ^ (W[t - 2] >>> 10);
        W[t] = (W[t - 16] + s0 + W[t - 7] + s1) >>> 0;
      }
      var a = H[0], b = H[1], c = H[2], d = H[3], e = H[4], f = H[5], g = H[6], h = H[7];
      for (t = 0; t < 64; t++) {
        var S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
        var ch = (e & f) ^ (~e & g);
        var temp1 = (h + S1 + ch + K[t] + W[t]) >>> 0;
        var S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
        var maj = (a & b) ^ (a & c) ^ (b & c);
        var temp2 = (S0 + maj) >>> 0;
        h = g; g = f; f = e; e = (d + temp1) >>> 0; d = c; c = b; b = a; a = (temp1 + temp2) >>> 0;
      }
      H[0] = (H[0] + a) >>> 0; H[1] = (H[1] + b) >>> 0; H[2] = (H[2] + c) >>> 0; H[3] = (H[3] + d) >>> 0;
      H[4] = (H[4] + e) >>> 0; H[5] = (H[5] + f) >>> 0; H[6] = (H[6] + g) >>> 0; H[7] = (H[7] + h) >>> 0;
    }
    var hex = '';
    for (var k = 0; k < 8; k++) hex += H[k].toString(16).padStart(8, '0');
    return hex;
  }

  function encodeInput(input) {
    try {
      return new TextEncoder().encode(input);
    } catch (err) {
      return utf8Bytes(input);
    }
  }

  async function sha256Hex(input) {
    var bytes = encodeInput(input);
    try {
      if (globalThis.crypto && globalThis.crypto.subtle && typeof globalThis.crypto.subtle.digest === 'function') {
        var buf = await globalThis.crypto.subtle.digest('SHA-256', bytes);
        return bufToHex(buf);
      }
    } catch (err) {}
    return sha256Fallback(bytes);
  }

  function hexEq(a, b) {
    if (typeof a !== 'string' || typeof b !== 'string' || a.length !== b.length) return false;
    var diff = 0;
    for (var i = 0; i < a.length; i++) diff |= a.charCodeAt(i) ^ b.charCodeAt(i);
    return diff === 0;
  }

  function mount() {
    var HASH = String(typeof MALEE_GATE_HASH === 'string' ? MALEE_GATE_HASH : '').toLowerCase();
    var KEY = typeof MALEE_GATE_KEY === 'string' ? MALEE_GATE_KEY : ('mps-gate:' + HASH);
    var root = document.documentElement;
    var gate = document.getElementById('gate');
    var form = document.getElementById('gate-form');
    var pass = document.getElementById('gate-pass');
    var toggle = document.getElementById('gate-toggle');
    var error = document.getElementById('gate-error');
    var submitBtn = document.getElementById('gate-submit');
    var field = document.querySelector('#gate .gate-field');
    var showcase = document.getElementById('showcase');
    var status = document.getElementById('gate-status');
    if (!gate || !form || !pass || !submitBtn) return;

    function setLockedA11y(locked) {
      if (showcase) {
        if (locked) {
          showcase.setAttribute('inert', '');
          showcase.setAttribute('aria-hidden', 'true');
        } else {
          showcase.removeAttribute('inert');
          showcase.removeAttribute('aria-hidden');
        }
      }
      if (locked) {
        gate.removeAttribute('aria-hidden');
        gate.removeAttribute('inert');
      } else {
        gate.setAttribute('aria-hidden', 'true');
        gate.setAttribute('inert', '');
      }
    }

    function showError(msg) {
      error.textContent = msg;
      pass.setAttribute('aria-invalid', 'true');
      pass.setAttribute('aria-describedby', 'gate-error');
      if (field) field.classList.add('is-error');
      form.classList.remove('is-shaking');
      void form.offsetWidth;
      form.classList.add('is-shaking');
      pass.focus();
    }

    function clearError() {
      if (!error.textContent) return;
      error.textContent = '';
      pass.removeAttribute('aria-invalid');
      pass.removeAttribute('aria-describedby');
      if (field) field.classList.remove('is-error');
    }

    function hideGate() {
      gate.style.display = 'none';
    }

    function unlock() {
      try { sessionStorage.setItem(KEY, '1'); } catch (err) {}
      pass.value = '';
      pass.blur();
      clearError();
      if (status) status.textContent = 'Showcase unlocked.';
      setLockedA11y(false);
      root.classList.remove('gate-locked');
      root.classList.add('gate-open', 'gate-reveal');
      if (typeof applyLang === 'function') applyLang();
      var finished = false;
      function finish() {
        if (finished) return;
        finished = true;
        hideGate();
      }
      gate.addEventListener('animationend', function (ev) {
        if (ev.target === gate) finish();
      });
      window.setTimeout(finish, 700);
    }

    toggle && toggle.addEventListener('click', function () {
      var start = pass.selectionStart;
      var end = pass.selectionEnd;
      var show = pass.type === 'password';
      pass.type = show ? 'text' : 'password';
      toggle.setAttribute('aria-pressed', show ? 'true' : 'false');
      toggle.setAttribute('aria-label', show ? 'Hide password' : 'Show password');
      toggle.classList.toggle('is-shown', show);
      pass.focus();
      try { pass.setSelectionRange(start, end); } catch (err) {}
    });

    pass.addEventListener('input', clearError);

    form.addEventListener('submit', function (ev) {
      ev.preventDefault();
      var value = pass.value;
      if (!value) {
        showError('Enter a password.');
        return;
      }
      submitBtn.disabled = true;
      sha256Hex(value).then(function (digest) {
        if (hexEq(digest, HASH)) unlock();
        else showError('Incorrect password.');
      }).catch(function () {
        showError('Could not check that password. Try again.');
      }).then(function () {
        submitBtn.disabled = false;
      });
    });

    var locked = root.classList.contains('gate-locked');
    setLockedA11y(locked);
    if (locked) {
      document.title = 'Malee — Private preview';
      window.requestAnimationFrame(function () { pass.focus(); });
    }
  }

  return { sha256Fallback: sha256Fallback, sha256Hex: sha256Hex, mount: mount };
});
