#!/usr/bin/env python3
"""WallyOS style switches (WireOS, Viccyware, WallyOS): the group map, written at build time.

Every clip and sound that ships belongs to the group it came from. Nothing is added: the map only lists what is
already on the robot, so a group that is switched off just isn't picked (engine: animation groups; vic-anim: the
choices inside a sound moment). See docs/wirepod-interface.md, "Style switches".

Clips (every name in the animation manifest):
  * wallyos    Wally's own clips (wallyos/animations, the screen-effect copies, the generators) and any clip
               WallyOS ships its own version of
  * viccyware  clips that came from Viccyware: ones WireOS doesn't have, or Viccyware's changed version of a
               WireOS clip (merge_anims.py, clip_sources.json)
  * wireos     WireOS's clips, also the ones Viccyware carried over unchanged
Sounds (Wwise event ids; an event that isn't listed counts as wireos):
  * wallyos    the events of Wally's own sound pack (Wally_Sounds.bnk) and the extra choices WallyOS added to
               existing sound moments (sound_variety.py ALT)
  * viccyware  events only Viccyware's sound packs have, and events Viccyware changed (other sound data)
Output: <staging>/config/engine/wally_styles.json
usage: style_map.py <staging cozmo_resources dir> <merge output dir (banks-work/anim-merge/robot)>"""
import glob, json, os, re, struct, sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
ROOT = os.environ.get("WALLYOS_ROOT", "/mnt/media/builder/projects/wallyos")
sys.path.insert(0, HERE)
from merge_banks import chunks, hirc_parse, fnv1

GROUPS = ("wireos", "viccyware", "wallyos")


def bank_objects(folder):
    """id -> raw HIRC object of every .bnk in a folder (first one wins, like the robot's load order)"""
    objs = {}
    for f in sorted(glob.glob(os.path.join(folder, "**", "*.bnk"), recursive=True)):
        c = dict(chunks(open(f, "rb").read()))
        if b"HIRC" in c:
            for i, r in hirc_parse(c[b"HIRC"]):
                objs.setdefault(i, r)
    return objs


def children(dump):
    """object -> child ids, from the wwiser dump of a bank folder (prepare_inputs.sh writes all.txt)"""
    kids = {}; cur = None
    for line in open(dump, errors="replace"):
        m = re.search(r"sid\s+ulID = (\d+)$", line.rstrip())
        if m:
            cur = int(m.group(1)); continue
        m = re.search(r"(?:ulChildID|ChildID) = (\d+)", line)
        if m and cur:
            kids.setdefault(cur, []).append(int(m.group(1)))
    return kids


def signatures(folder):
    """event id -> what it plays: per action its type and the sound data (media id and size) under its target"""
    objs = bank_objects(folder)
    kids = children(os.path.join(folder, "all.txt"))
    memo = {}

    def sig(i, depth=0):
        if i in memo:
            return memo[i]
        r = objs.get(i)
        if r is None or depth > 40:
            return ("missing", i)
        if r[0] == 2:                           # sound: source id and in-memory size (AkBankSourceData)
            out = ("snd",) + struct.unpack_from("<II", r, 14)
        else:
            out = ("node", r[0], tuple(sorted(sig(c, depth + 1) for c in kids.get(i, []) if c != i)))
        memo[i] = out
        return out

    out = {}
    for i, r in objs.items():
        if r[0] != 4:
            continue
        n = r[9]
        acts = []
        for a in struct.unpack_from("<%dI" % n, r, 10):
            ar = objs.get(a)
            if ar and ar[0] == 3:
                acts.append((struct.unpack_from("<H", ar, 9)[0], sig(struct.unpack_from("<I", ar, 11)[0])))
        out[i] = tuple(sorted(acts))
    return out


def main():
    stage, merged = sys.argv[1], sys.argv[2]
    # ---- clips
    manifest = [e["name"] for e in json.load(open(os.path.join(stage, "assets/anim_manifest.json")))]
    sources = json.load(open(os.path.join(merged, "clip_sources.json")))
    own = set()
    for f in glob.glob(os.path.join(REPO, "wallyos/animations/*.json")):
        own |= set(json.load(open(f)))
    clips = {g: [] for g in GROUPS}
    for n in sorted(set(manifest)):
        g = "wallyos" if (n in own or n not in sources) else sources[n]
        clips[g].append(n)
    # ---- sounds
    w = signatures(os.path.join(ROOT, "banks-work/wireos"))
    v = signatures(os.path.join(ROOT, "banks-work/viccy"))
    viccy = sorted(i for i, s in v.items() if i not in w or w[i] != s)
    wally = set()
    for f in glob.glob(os.path.join(stage, "sound/**/Wally_Sounds.bnk"), recursive=True):
        wally |= {i for i, r in hirc_parse(dict(chunks(open(f, "rb").read()))[b"HIRC"]) if r[0] == 4}
    import sound_variety
    for _rx, _match, variants, _first in sound_variety.ALT:
        for ev, _share in variants:
            wally.add(ev if isinstance(ev, int) else fnv1(ev.lower()))
    sounds = {"viccyware": [i for i in viccy if i not in wally], "wallyos": sorted(wally)}
    out = os.path.join(stage, "config/engine/wally_styles.json")
    json.dump({"clips": clips, "sounds": sounds}, open(out, "w"), separators=(",", ":"))
    print("style map: clips", {g: len(c) for g, c in clips.items()},
          "| sounds viccyware", len(sounds["viccyware"]), "(changed by Viccyware:", sum(1 for i in viccy if i in w), ")",
          "wallyos", len(sounds["wallyos"]), "->", out, os.path.getsize(out), "bytes")


if __name__ == "__main__":
    main()
