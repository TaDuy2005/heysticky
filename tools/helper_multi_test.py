"""Check: the helper's per-Sticky keys, the move of the old single key, and offers held back after Cancel.
usage: /usr/bin/python3 -I tools/helper_multi_test.py   (from the repo root; nothing is opened or written)"""
import importlib.util, os, sys, time

spec = importlib.util.spec_from_file_location("helper", os.path.join(os.path.dirname(__file__), "..", "helper", "heysticky_helper.py"))
h = importlib.util.module_from_spec(spec)
spec.loader.exec_module(h)

A, B = "aaaaaaaaaaaa", "bbbbbbbbbbbb"

# chip ID from HELLO; older firmware sends none
assert h.hello_chip("HEYSTICKY HELLO 1.3.1 5CE612015100") == "5ce612015100"
assert h.hello_chip("HEYSTICKY HELLO 1.3.1") == ""

# the old single key is tried for any Sticky, and moves under the chip ID that accepts it
cfg = {"key": "old"}
assert h.key_for(cfg, A) == "old" and h.key_for(cfg, B) == "old"
cfg = h.remember(cfg, A, "old")
assert cfg == {"stickies": {A: "old"}}
assert h.key_for(cfg, B) is None  # a second Sticky has no key: it gets an offer

# a second Sticky, then a reset first Sticky re-pairs: one key each, the old one replaced
cfg = h.remember(cfg, B, "kb")
cfg = h.remember(cfg, A, "ka2")
assert cfg["stickies"] == {A: "ka2", B: "kb"} and sorted(h.all_keys(cfg)) == ["ka2", "kb"]

# firmware without a chip ID keeps the single key; unpair forgets just the Sticky that sent its key
cfg = h.remember(cfg, "", "legacy")
assert h.key_for(cfg, "") == "legacy"
cfg = h.forget(cfg, "kb")
assert cfg["stickies"] == {A: "ka2"} and cfg["key"] == "legacy"


class FakePort:
    def __init__(self, answer): self.sent, self.answer = [], answer
    def send(self, line): self.sent.append(line)
    def wait(self, prefix, secs): return self.answer


h.pair_line = lambda key: f"HEYSTICKY PAIR {key}"  # no scutil / ifconfig in the check
h.log = lambda msg: None

# not on AI Usage: nothing shows, asked again next round
p = FakePort("HEYSTICKY NOTOPEN")
assert h.offer(p, "/dev/x", A, {}) is False and len(p.sent) == 1

# cancelled a minute ago: no offer is even sent
p = FakePort(None)
assert h.offer(p, "/dev/x", A, {A: time.time() - 60}) is False and p.sent == []
# ...but after OFFER_AGAIN_S it is, and a thread now waits on the port for the tap
p = FakePort(None)
p.close = lambda: None
declined = {A: time.time() - h.OFFER_AGAIN_S - 1}
assert h.offer(p, "/dev/x", A, declined) is True and len(p.sent) == 1

print("helper_multi_test: all passed")
