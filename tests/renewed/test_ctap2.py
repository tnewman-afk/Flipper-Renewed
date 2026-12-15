"""Security key CTAP2 against an independent client: every signature checked with P-256 math
written here, U2F key handles from the U2F derivation, malformed requests fuzzed."""
import hashlib
import hmac
import os
import random
import struct
import subprocess
import tempfile
from pathlib import Path

from host import ROOT, compiler

MBEDTLS = ["aes", "bignum", "bignum_core", "ecdsa", "ecp", "ecp_curves", "md", "md5",
           "platform_util", "ripemd160", "sha1", "sha256", "des",
           # The host linker keeps every function, so these unused-on-device ones must resolve
           "constant_time", "asn1write", "asn1parse"]
SOURCES = ["tests/renewed/ctap2_runner.c"] + [
    f"applications/main/u2f/fido/{n}.c" for n in ("ctap2", "cbor", "fido_keys", "passkeys")
] + [f"lib/mbedtls/library/{n}.c" for n in MBEDTLS]

# ---------------------------------------------------------------- CBOR

def enc(v):
    def head(major, n):
        if n < 24:
            return bytes([major << 5 | n])
        for info, fmt in ((24, ">B"), (25, ">H"), (26, ">I"), (27, ">Q")):
            if n < 1 << (8 * struct.calcsize(fmt)):
                return bytes([major << 5 | info]) + struct.pack(fmt, n)
    if isinstance(v, bool):
        return b"\xf5" if v else b"\xf4"
    if isinstance(v, int):
        return head(0, v) if v >= 0 else head(1, -1 - v)
    if isinstance(v, bytes):
        return head(2, len(v)) + v
    if isinstance(v, str):
        b = v.encode()
        return head(3, len(b)) + b
    if isinstance(v, list):
        return head(4, len(v)) + b"".join(enc(x) for x in v)
    if isinstance(v, dict):
        return head(5, len(v)) + b"".join(enc(k) + enc(x) for k, x in v.items())
    raise TypeError(v)


def dec(b, i=0):
    ib = b[i]
    major, info = ib >> 5, ib & 31
    i += 1
    if info < 24:
        n = info
    else:
        size = {24: 1, 25: 2, 26: 4, 27: 8}[info]
        n = int.from_bytes(b[i:i + size], "big")
        i += size
    if major == 0:
        return n, i
    if major == 1:
        return -1 - n, i
    if major == 2:
        return bytes(b[i:i + n]), i + n
    if major == 3:
        return b[i:i + n].decode(), i + n
    if major == 4:
        out = []
        for _ in range(n):
            x, i = dec(b, i)
            out.append(x)
        return out, i
    if major == 5:
        out, keys = {}, []
        for _ in range(n):
            k, i = dec(b, i)
            x, i = dec(b, i)
            out[k] = x
            keys.append(k)
        out["__order__"] = keys
        return out, i
    if major == 7:
        return {20: False, 21: True, 22: None}[info], i
    raise ValueError(major)


def canonical(keys):
    """CTAP2 canonical order: shorter encodings first, then bytewise."""
    encoded = [enc(k) for k in keys]
    return encoded == sorted(encoded, key=lambda e: (len(e), e))

# ---------------------------------------------------------------- P-256

P = 2**256 - 2**224 + 2**192 + 2**96 - 1
N = 0xFFFFFFFF00000000FFFFFFFFFFFFFFFFBCE6FAADA7179E84F3B9CAC2FC632551
A = -3
B = 0x5AC635D8AA3A93E7B3EBBD55769886BC651D06B0CC53B0F63BCE3C3E27D2604B
G = (0x6B17D1F2E12C4247F8BCE6E563A440F277037D812DEB33A0F4A13945D898C296,
     0x4FE342E2FE1A7F9B8EE7EB4A7C0F9E162BCE33576B315ECECBB6406837BF51F5)


def add(p, q):
    if p is None:
        return q
    if q is None:
        return p
    if p[0] == q[0] and (p[1] + q[1]) % P == 0:
        return None
    if p == q:
        lam = (3 * p[0] * p[0] + A) * pow(2 * p[1], -1, P) % P
    else:
        lam = (q[1] - p[1]) * pow(q[0] - p[0], -1, P) % P
    x = (lam * lam - p[0] - q[0]) % P
    return x, (lam * (p[0] - x) - p[1]) % P


def mul(k, p=G):
    r = None
    while k:
        if k & 1:
            r = add(r, p)
        p = add(p, p)
        k >>= 1
    return r


def on_curve(pt):
    x, y = pt
    return (y * y - (x * x * x + A * x + B)) % P == 0


def der_to_rs(sig):
    assert sig[0] == 0x30 and sig[1] == len(sig) - 2, "DER sequence"
    i, out = 2, []
    for _ in range(2):
        assert sig[i] == 2
        n = sig[i + 1]
        v = sig[i + 2:i + 2 + n]
        assert n == 1 or not (v[0] == 0 and v[1] < 0x80), "minimal integer"
        assert v[0] < 0x80, "positive integer"
        out.append(int.from_bytes(v, "big"))
        i += 2 + n
    assert i == len(sig)
    return out


def verify(pub, message, sig):
    r, s = der_to_rs(sig)
    assert 0 < r < N and 0 < s < N
    e = int.from_bytes(hashlib.sha256(message).digest(), "big")
    w = pow(s, -1, N)
    pt = add(mul(e * w % N), mul(r * w % N, pub))
    return pt is not None and pt[0] % N == r

# ---------------------------------------------------------------- runner


class Key:
    def __init__(self, exe):
        self.proc = subprocess.Popen([exe], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, encoding="utf-8")

    def line(self, text):
        self.proc.stdin.write(text + "\n")
        self.proc.stdin.flush()

    def request(self, cmd, params=None, raw=None):
        payload = bytes([cmd]) + (raw if raw is not None else (enc(params) if params is not None else b""))
        self.line("req " + payload.hex())
        asks = []
        while True:
            out = self.proc.stdout.readline().strip()
            if out.startswith("resp "):
                data = bytes.fromhex(out[5:])
                body = dec(data, 1)[0] if len(data) > 1 else None
                return data[0], body, asks
            asks.append(out)

    def count(self):
        self.line("count")
        return int(self.proc.stdout.readline().split()[1])


def parse_auth(auth):
    out = {"rp": auth[:32], "flags": auth[32], "counter": int.from_bytes(auth[33:37], "big")}
    if out["flags"] & 0x40:
        out["aaguid"] = auth[37:53]
        n = int.from_bytes(auth[53:55], "big")
        out["cred"] = auth[55:55 + n]
        key, end = dec(auth, 55 + n)
        assert end == len(auth), "attested data must end the authenticator data"
        assert key["__order__"] == [1, 3, -1, -2, -3]
        assert key[1] == 2 and key[3] == -7 and key[-1] == 1
        out["pub"] = (int.from_bytes(key[-2], "big"), int.from_bytes(key[-3], "big"))
        assert on_curve(out["pub"])
    else:
        assert len(auth) == 37
    return out


def main():
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / ("ctap2.exe" if os.name == "nt" else "ctap2")
        flags = ["-D_CRT_SECURE_NO_WARNINGS"] if os.name == "nt" else []
        subprocess.run([compiler(), "-std=gnu11", "-O1", "-w", *flags, "-DMBEDTLS_CONFIG_FILE=\"mbedtls_cfg.h\"",
                        "-I", str(ROOT), "-I", str(ROOT / "lib"), "-I", str(ROOT / "lib/mbedtls/include"),
                        *(str(ROOT / s) for s in SOURCES), "-o", str(exe)], check=True)
        run_suite(str(exe))


def make(key, rp="github.com", user_id=b"\x01\x02", name="octo", display="Octo Cat", rk=False, uv=False,
         exclude=None, algs=(-7,), extra=None):
    params = {1: hashlib.sha256(b"clientData" + rp.encode()).digest(),
              2: {"id": rp, "name": rp.title()},
              3: {"id": user_id, "name": name, "displayName": display},
              4: [{"alg": a, "type": "public-key"} for a in algs]}
    if exclude:
        params[5] = [{"type": "public-key", "id": c} for c in exclude]
    opts = {}
    if rk:
        opts["rk"] = True
    if uv:
        opts["uv"] = True
    if opts:
        params[7] = opts
    if extra:
        params.update(extra)
    status, body, asks = key.request(0x01, params)
    return status, body, asks, params[1]


def assertion(key, rp="github.com", allow=None, up=None, uv=False, extra=None):
    cdh = hashlib.sha256(b"assert" + rp.encode()).digest()
    params = {1: rp, 2: cdh}
    if allow is not None:
        params[3] = [{"type": "public-key", "id": c} for c in allow]
    opts = {}
    if up is not None:
        opts["up"] = up
    if uv:
        opts["uv"] = True
    if opts:
        params[5] = opts
    if extra:
        params.update(extra)
    status, body, asks = key.request(0x02, params)
    return status, body, asks, cdh


def run_suite(exe):
    key = Key(exe)
    try:
        suite(key)
    finally:
        if key.proc.poll() is None:
            key.proc.kill()
            key.proc.wait(timeout=10)


def suite(key):
    device_key = bytes(range(32))
    key.line("key " + device_key.hex())
    key.line("answer yes")

    # getInfo: versions, AAGUID, options, and uv only once a PIN exists
    status, info, _ = key.request(0x04)
    assert status == 0 and info["__order__"] == [1, 3, 4, 5]
    assert info[1] == ["U2F_V2", "FIDO_2_0"] and len(info[3]) == 16
    assert info[4]["rk"] and info[4]["up"] and not info[4]["plat"] and "uv" not in info[4]
    assert canonical(info[4]["__order__"])
    key.line("uv 1")
    assert key.request(0x04)[1][4]["uv"] is True

    # makeCredential: packed self attestation verifies with the new credential's key
    status, att, asks, cdh = make(key)
    assert status == 0, hex(status)
    assert att["__order__"] == [1, 2, 3] and att[1] == "packed"
    assert att[3]["__order__"] == ["alg", "sig"] and att[3]["alg"] == -7
    auth = parse_auth(att[2])
    assert auth["rp"] == hashlib.sha256(b"github.com").digest()
    assert auth["flags"] == 0x41 and len(auth["cred"]) == 49
    assert verify(auth["pub"], att[2] + cdh, att[3]["sig"])
    assert asks[0].startswith("ask kind=0 rp=github.com user=octo passkey=0 uv=0")
    cred, pub, last = auth["cred"], auth["pub"], auth["counter"]

    # getAssertion with the credential: signature verifies, counter climbs, no user map
    status, body, asks, cdh = assertion(key, allow=[os.urandom(49), cred])
    assert status == 0, hex(status)
    assert body["__order__"] == [1, 2, 3] and body[1]["id"] == cred
    a = parse_auth(body[2])
    assert a["flags"] == 0x01 and a["counter"] > last
    assert verify(pub, body[2] + cdh, body[3])
    last = a["counter"]

    # The credential is tied to its site and cannot be forged
    assert assertion(key, rp="evil.example", allow=[cred])[0] == 0x2E
    forged = bytearray(cred)
    forged[-1] ^= 1
    assert assertion(key, allow=[bytes(forged)])[0] == 0x2E

    # Silent check (up=false) signs without asking and without the UP flag
    status, body, asks, cdh = assertion(key, allow=[cred], up=False)
    assert status == 0 and not asks and parse_auth(body[2])["flags"] == 0
    assert verify(pub, body[2] + cdh, body[3])

    # U2F key handles made by u2f.c keep working through CTAP2
    rp_hash = hashlib.sha256(b"google.com").digest()
    nonce = bytes(range(100, 132))
    priv = hmac.new(device_key, rp_hash + nonce, hashlib.sha256).digest()
    handle = hmac.new(device_key, priv + rp_hash, hashlib.sha256).digest() + nonce
    status, body, asks, cdh = assertion(key, rp="google.com", allow=[handle])
    assert status == 0 and body[1]["id"] == handle
    assert verify(mul(int.from_bytes(priv, "big")), body[2] + cdh, body[3])
    assert assertion(key, rp="google.com", allow=[handle[:-1] + b"\x00"])[0] == 0x2E

    # Passkeys: stored, found without an allow list, user id returned, names only with UV
    status, att, asks, _ = make(key, rp="example.com", user_id=b"user-1", name="alice@example.com",
                                display="Alice", rk=True)
    assert status == 0 and "passkey=1" in asks[0]
    first = parse_auth(att[2])
    status, body, asks, cdh = assertion(key, rp="example.com")
    assert status == 0 and body["__order__"] == [1, 2, 3, 4]
    assert body[1]["id"] == first["cred"] and body[4] == {"id": b"user-1", "__order__": ["id"]}
    assert "user=alice@example.com" in asks[0]
    assert verify(first["pub"], body[2] + cdh, body[3])
    key.line("answer yes verified")
    status, body, asks, cdh = assertion(key, rp="example.com", uv=True)
    assert status == 0 and parse_auth(body[2])["flags"] == 0x05
    assert body[4]["__order__"] == ["id", "name", "displayName"]
    assert body[4]["name"] == "alice@example.com" and body[4]["displayName"] == "Alice"

    # A second account: the person picks it on the Flipper, newest listed first
    key.line("answer yes")
    status, att, _, _ = make(key, rp="example.com", user_id=b"user-2", name="bob", display="Bob", rk=True)
    second = parse_auth(att[2])
    key.line("answer yes choose 1")
    status, body, asks, cdh = assertion(key, rp="example.com")
    assert status == 0 and "accounts=2" in asks[0]
    assert asks[1] == "account 0 bob" and asks[2] == "account 1 alice@example.com"
    assert body[4]["id"] == b"user-1" and verify(first["pub"], body[2] + cdh, body[3])
    key.line("answer yes")

    # Registering the same account again replaces it rather than adding one
    count = key.count()
    status, att, _, _ = make(key, rp="example.com", user_id=b"user-2", name="bob2", rk=True)
    assert status == 0 and key.count() == count

    assert assertion(key, rp="example.com", allow=[second["cred"]])[0] == 0x2E
    current = parse_auth(att[2])["cred"]
    assert assertion(key, rp="example.com", up=False)[0] == 0x2C
    assert 4 not in assertion(key, rp="example.com", allow=[current], up=False)[1]
    assert make(key, rp="foo.example\x00bar.example")[0] == 0x12
    assert key.request(0x01, raw=b"\x00" * 1200)[0] == 0x03
    key.line("save 0")
    assert make(key, rp="example.com", user_id=b"user-2", rk=True)[0] == 0x7F
    assert make(key, rp="fresh.example", rk=True)[0] == 0x7F
    assert key.count() == count
    assert assertion(key, rp="example.com", allow=[current])[0] == 0
    key.line("save 1")

    # excludeList: already registered, after the person confirms
    status, _, asks, _ = make(key, exclude=[cred])
    assert status == 0x19 and len(asks) == 1

    # Refusals and limits
    key.line("answer no")
    assert make(key)[0] == 0x27
    key.line("answer timeout")
    assert assertion(key, allow=[cred])[0] == 0x2F
    key.line("answer cancel")
    assert assertion(key, allow=[cred])[0] == 0x2D
    key.line("answer yes")
    assert make(key, uv=True)[0] == 0x27, "UV asked but the PIN was not entered"
    key.line("uv 0")
    assert make(key, uv=True)[0] == 0x2B and assertion(key, allow=[cred], uv=True)[0] == 0x2B
    key.line("uv 1")
    assert make(key, algs=(-257,))[0] == 0x26
    assert make(key, extra={8: b""})[0] == 0x35, "zero-length pinAuth selects this key"
    assert make(key, extra={8: b"\x01" * 16})[0] == 0x33
    assert key.request(0x01, {1: b"\x00" * 32})[0] == 0x14
    assert key.request(0x01, raw=b"\x00")[0] == 0x11
    assert assertion(key, rp="nobody.example")[0] == 0x2E
    assert key.request(0x08)[0] == 0x30
    assert key.request(0x06, {1: 1, 2: 1})[0] == 0x01
    assert make(key, extra={7: {"up": False}})[0] == 0x2C
    assert assertion(key, allow=[cred], extra={5: {"rk": True}})[0] == 0x2C

    # The store refuses a 25th passkey
    for i in range(30):
        status = make(key, rp=f"site{i}.example", user_id=bytes([i]), rk=True)[0]
        if status:
            break
    assert status == 0x28 and key.count() == 24

    # Invalid text must not reach account labels or the prompt on the host.
    for malformed in (b"\x80", b"\xc0\x80", b"\xed\xa0\x80", b"\xc8", b"\xf4\x91\x80\x80"):
        request = enc({1: b"a" * 32, 2: {"id": "test.example"}, 3: {"id": b"a", "name": "X" * len(malformed)},
                       4: [{"alg": -7, "type": "public-key"}]})
        status, _, prompts = key.request(1, raw=request.replace(b"X" * len(malformed), malformed))
        assert status != 0 and not prompts

    # Hostile input never crashes: truncations and bit flips of real requests
    rng = random.Random(7)
    good = [bytes([1]) + enc({1: b"\x00" * 32, 2: {"id": "a.b"}, 3: {"id": b"u", "name": "n"},
                              4: [{"alg": -7, "type": "public-key"}]}),
            bytes([2]) + enc({1: "github.com", 2: b"\x11" * 32, 3: [{"type": "public-key", "id": cred}]})]
    deep = bytes([2]) + b"\xa1\x01" + b"\x81" * 40 + b"\x00"
    huge = bytes([2]) + b"\xbb" + b"\xff" * 8
    for raw in [deep, huge, b"\x02\x9b" + b"\xff" * 8, b"\x01\x7a\xff\xff\xff\xff"]:
        status = key.request(raw[0], raw=raw[1:])[0]
        assert status != 0
    for _ in range(3000):
        base = bytearray(rng.choice(good))
        if rng.random() < 0.5:
            base = base[:rng.randrange(2, len(base))]
        for _ in range(rng.randrange(1, 4)):
            base[rng.randrange(1, len(base))] = rng.randrange(256)
        key.request(base[0], raw=bytes(base[1:]))
    assert key.proc.poll() is None, "runner crashed on hostile input"

    # The firmware refuses a host reset. Only the simulated platform enables it.
    assert key.request(0x07)[0] == 0x30 and key.count() == 24
    key.line("allow_reset")
    # Reset forgets passkeys and the device key: old credentials stop working
    status, _, asks = key.request(0x07)
    assert status == 0 and asks[0].startswith("ask kind=3")
    assert key.count() == 0
    assert assertion(key, allow=[cred])[0] == 0x2E and assertion(key, rp="example.com")[0] == 0x2E

    key.proc.stdin.close()
    key.proc.wait(timeout=10)
    print("CTAP2: info, registration, sign-in, passkeys with choice and UV, U2F handles, "
          "refusals, store limit, 3000 hostile requests and reset passed")


if __name__ == "__main__":
    main()
