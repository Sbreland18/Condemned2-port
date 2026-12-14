"""Build the mouse edits for the game's Scaleform menus (patches/menu_mouse.cpp).

Usage: python -I tools/menu_mouse.py <interface/common.bndl> > patches/menu_mouse.inc

The menus (main menu, pause, Options and their pages, the multiplayer screens) are classes
derived from Control.CMenu in two code movies of the player's own interface\\common.bndl: the
front end's and the in-game player's. None of them has mouse code. This adds one routine to each
movie, shared by every menu class, and changes nothing else in the game's code:

Each piece is a top-level statement `_global.<name> = function ...` (or the install itself),
run once when the class tag holding it is defined:

  __MU     wraps Control.CMenu.prototype.UpdateFocus (the original kept in __UF). Every menu
           calls it when its focus moves, and the screens on show call it every frame (directly
           or through super): the menu is stamped with the time (getTimer) in __f, its clip
           m_mcMenu and the Single Player screen's difficulty list (difficultyMenu_Ref) are
           marked with the menu (__mm), and the last caller has the keys (_global.__mt). The
           marks are made again every frame, so a screen whose clips the timeline rebuilds
           (the screens after the main menu) is found as well as the first one.
  __MF     the tick, onEnterFrame of an empty clip on _root: trace(MARKER), or trace(CLICK) while
           the cursor is on a row (_global.__mh), answered by patches/scaleform_log.cpp, not
           logged. In the front end it reports every frame (no gameplay there: screens that are
           not menus, the Unlockables list, keep the cursor free); in game only while the clip
           of the menu with the keys is visible (the pause menu, not the HUD). The port frees
           the cursor while the reports come; a left press handed to a movie followed by a
           CLICK report is A for the player.
  onMouseMove  (on _global, a Mouse listener; also its onMouseDown) the entity under the cursor
           (Mouse.getTopMostEntity() with gfxExtensions on) and its first ancestor marked by a
           menu stamped in the last 200 ms, passing through (hitTestDisable, undone at the end)
           anything else: a screen dimmer, a covered screen, a row's highlight splat.
  __MR     the row: the first name between the entity and the marked clip that contains one of
           the menu's frame labels ('Main_Options_MC' and 'options', 'photo_txf' and 'photo');
           a menu of one row needs none; else __MK. The focus goes there through the menu's own
           HandleKeyDown with Up / Down (38 / 40), so each menu does its own highlight and sound.
           The Single Player screen choosing a difficulty keeps its focus in m_CurDiffSelected
           over m_DifficultyFrames instead of m_nFocusIndex over m_FrameLabels.
  __MK     an unnamed row's index: how many rows are above it among its visible siblings with
           text, each text counted once (some menus draw every row twice, a shadow under it):
           the Options page tabs, the Extras rows, the difficulty list's Normal row.
  install  gfxExtensions = true; Mouse.addListener(_global); onMouseDown = onMouseMove; the
           UpdateFocus wrapper; the tick's clip. It runs in a tag after Control.CMenu's and
           after __MU's, __MF's and onMouseMove's; the others are looked up when used.

Right click (B), the wheel (Up / Down) and the cursor are the port's (runtime/input).
MENU_MOUSE_DEBUG=1 adds traces of the entity, the menu and the row; 3 traces an unnamed row's
siblings; 4 traces every UpdateFocus caller (for finding how a new screen is built; not for
release).

The routine needs room: the pieces go into class tags that lose their trace(...) statements
(debug output, not shown), removed with every branch, function size and block size recomputed
(tools/avm1.py); build() packs the pieces into the tags that have room (a backtracking search), each before
its tag's End. The tag keeps its length,
so nothing else moves. No game data is stored: the tables are copy / literal operations over the
player's own bytes (the literals are the port's code and recomputed numbers), checked by hashes
before and after (patches/menu_mouse.cpp, RebuildSpan).
"""
import os
import re
import struct
import sys

sys.path.insert(0, __file__.rsplit("\\", 1)[0].rsplit("/", 1)[0])
import avm1  # noqa: E402
from avm1 import Asm, Reg, UNDEF, NULL  # noqa: E402

CHUNK = 0x10000  # the archive reader hands the bundle out in 64 KB chunks

# (name, movie offset in common.bndl, class whose DoInitAction tag hosts the routine)
TARGETS = [("front end", 0x11AF588), ("in-game", 0xD457AD)]
# tags other edits change (patches/pause_menu.cpp, multiplayer_menu.cpp, pc_settings_menu.cpp)
EXCLUDE_CLASSES = ["CPauseMenu", "CMultiMenu"]
EXCLUDE_NAMES = [b"\0m_menuFrameLabels\0"]  # the options root class (PC Settings row)

MARKER = "#PORT_MENU_MOUSE"
CLICK = "#PORT_MENU_CLICK"
FRONT_END = False  # building the front end's routine (its tick reports every frame: see routine)
DEBUG = int(os.environ.get("MENU_MOUSE_DEBUG", "0"))  # trace()s in the hover routine, to test
DEPTH = 1048000  # the tick clip's depth in the menu clip (createEmptyMovieClip's highest range)




def fnv1a(data):
    h = 0xCBF29CE484222325
    for b in data:
        h = ((h ^ b) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return h


def tags(m, p, end):
    out = []
    while p < end:
        h = struct.unpack("<H", m[p:p + 2])[0]
        code, length, q = h >> 6, h & 0x3F, p + 2
        if length == 0x3F:
            length = struct.unpack("<I", m[q:q + 4])[0]
            q += 4
        out.append((code, p, q, length))
        p = q + length
        if code == 0:
            break
    return out


def movie_tags(m):
    nbits = m[8] >> 3
    return tags(m, 8 + (5 + 4 * nbits + 7) // 8 + 4, len(m))


def class_tag(m, name):
    """The DoInitAction tag that defines _global.<name> (its code starts, after the constant
    pool, with `Push '_global'; GetVariable; Push '<name>'`)."""
    for code, p, q, length in movie_tags(m):
        if code != 59:
            continue
        items = avm1.decode(m, q + 2, q + length)
        pool = read_pool(m, q + 2)
        if not pool or len(items) < 4 or items[0].op != 0x88:
            continue
        first, third = items[1], items[3]
        if first.op == 0x96 and third.op == 0x96 and third.data in (b"\x08" + bytes([pool.index(name)]) if name in pool else b"-",):
            return p, q, length
    raise SystemExit("class %s: no DoInitAction tag" % name)


def read_pool(code, p):
    if code[p] != 0x88:
        return None
    n = struct.unpack("<H", code[p + 3:p + 5])[0]
    return [s.decode("latin1") for s in code[p + 5:].split(b"\0")[:n]]


# ---- the routine ------------------------------------------------------------------------

def routine(pool, piece):
    """The bytes of one piece of the routine (see the module docstring), a top-level statement."""
    P = {s: i for i, s in enumerate(pool)}
    r1, r2, r3, r4, r5, r6, r7, r8, r9, r10 = (Reg(i) for i in range(1, 11))

    def g(a, name):  # push _global.<name>
        a.push("_global").op("GetVariable").push(name).op("GetMember")

    def setg(a, name, *value):  # _global.<name> = value (pushed)
        a.push("_global").op("GetVariable").push(name, *value).op("SetMember")

    # the string literals each piece pushes (avm1.LITERALS) are counted for that piece alone
    base = dict(avm1.LITERALS)
    avm1.LITERALS.clear()
    lits = {}

    def mark(name):
        lits[name] = dict(avm1.LITERALS)
        avm1.LITERALS.clear()

    def count(name):
        for d in (base, lits.get(name, {})):
            for k_, n_ in d.items():
                avm1.LITERALS[k_] = avm1.LITERALS.get(k_, 0) + n_

    def cmenu_proto(a):  # push Control.CMenu.prototype
        a.push("_global").op("GetVariable").push("Control").op("GetMember").push("CMenu").op("GetMember")
        a.push("prototype").op("GetMember")

    # UpdateFocus wrapper (this r1, arguments r2): every menu calls Control.CMenu's UpdateFocus
    # when its focus moves, and the screens on show call it every frame: the menu is stamped
    # with the time (getTimer), and its clip (and the Single Player screen's difficulty list) marked
    # with the menu; the last caller has the keys
    u = Asm(P)
    setg(u, "__mt", r1)
    u.push(r1, "__f").op("GetTime", "SetMember")
    if DEBUG == 4:
        u.push("UF ", r1, "m_szClassName").op("GetMember", "Add2").push(" ", r1, "m_mcMenu").op("GetMember").push("_visible").op("GetMember", "Add2", "Add2", "Trace")
    u.push(r1, "m_mcMenu").op("GetMember").push("__mm", r1).op("SetMember")
    u.push(r1, "difficultyMenu_Ref").op("GetMember").push("__mm", r1).op("SetMember")
    u.push(r2, r1, 2)
    g(u, "__UF")
    u.push("apply").op("CallMethod", "Return")

    mark("__MU")

    # tick (onEnterFrame of the port's empty clip on _root; _root r2): while the menu with the
    # keys is visible, tells the port a menu is up
    t = Asm(P)
    if FRONT_END:
        t.jump("report")
    g(t, "__mt")
    t.store(3).push(UNDEF).op("Equals2").if_("ret")
    t.push(r3, "m_mcMenu").op("GetMember").store(3).push("_visible").op("GetMember", "Not").if_("ret")
    t.push(r3, "_parent").op("GetMember").push("_visible").op("GetMember", "Not").if_("ret")
    # the cursor on a row (hover set __mh) is reported with the other marker: after a left
    # press, the port presses A
    t.label("report")
    g(t, "__mh")
    t.op("Not").if_("plain")
    t.push(CLICK).jump("say")
    t.label("plain")
    t.push(MARKER)
    t.label("say")
    t.op("Trace")  # the player's trace() goes to its log hook (patches/scaleform_log.cpp)
    t.label("ret")

    mark("__MF")

    # hover (Mouse.onMouseMove; also run by the click): the entity under the cursor and its
    # first ancestor marked with a menu that called UpdateFocus in the last frames (a screen on
    # show); art of anything else (a screen dimmer, a covered screen) is passed through. On
    # the way up, the first name containing one of the menu's frame labels is the row (a menu
    # of one row needs no name); the focus goes there with the menu's own Up / Down.
    # _global.__mh = the row's menu (undefined when there is none).
    h = Asm(P)
    setg(h, "__mh", UNDEF)
    h.push(0, "Array").op("NewObject").store(9).op("Pop")  # r9: the entities passed through
    h.label("top")
    h.push(0, "Mouse").op("GetVariable").push("getTopMostEntity").op("CallMethod").store(2).store(3)
    if DEBUG == 1:
        h.op("Trace")
    else:
        h.op("Pop")
    h.push(r2, UNDEF).op("Equals2").if_("ret")
    h.label("up")  # r3 climbs to a marked clip; a hidden clip on the way hides the entity
    h.push(r3, UNDEF).op("Equals2").if_("hide")
    h.push(r3, "_visible").op("GetMember", "Not").if_("hide")
    h.push(r3, "__mm").op("GetMember").store(4).push(UNDEF).op("Equals2", "Not").if_("menu")
    h.label("climb")
    h.push(r3, "_parent").op("GetMember").store(3).op("Pop").jump("up")
    h.label("menu")  # a menu on show (stamped in the last 200 ms), else climb on
    h.push(r4, "__f").op("GetMember").push(200).op("Add2", "GetTime", "Less2").if_("climb")
    if DEBUG == 1:
        h.push("in ", r4, "m_szClassName").op("GetMember", "Add2", "Trace")
    # the row (__MR): true when the entity is to be passed through
    h.push(r3, r2, r4, 3)
    g(h, "__MR")
    h.push(UNDEF).op("CallMethod").if_("hide")
    h.jump("ret")
    h.label("hide")
    h.push(r2, "hitTestDisable", True).op("SetMember")
    h.push(r2, 1, r9, "push").op("CallMethod", "Pop").jump("top")

    mark("onMouseMove")

    # row (__MR: menu r1, entity r2, marked clip r3): r4 the menu's labels, r5 the name of its
    # focus (the Single Player screen choosing a difficulty moves its own m_CurDiffSelected over
    # m_DifficultyFrames); on the way up from the entity, the first name containing a label is
    # row r7 (a menu of one row needs no name); the focus goes there with the menu's own Up /
    # Down and _global.__mh = the menu. Returns true for art that is not a row.
    w = Asm(P)
    w.push(r2).store(9).op("Pop")
    w.push(r1, "m_FrameLabels").op("GetMember").store(4).op("Pop")
    w.push("m_nFocusIndex").store(5).op("Pop")
    w.push(r1, "m_bChoosingDifficulty").op("GetMember", "Not").if_("lbl")
    w.push(r1, "m_DifficultyFrames").op("GetMember").store(4).op("Pop")
    w.push("m_CurDiffSelected").store(5).op("Pop")
    w.label("lbl")
    w.push(0).store(7).op("Pop")
    w.push(r4, "length").op("GetMember").store(6).push(2).op("Less2").if_("row")  # one row
    # rows are found by their text: other art in a menu (a row's highlight, which reaches over
    # the row above) is passed through
    w.push(r2, "text").op("GetMember").push(UNDEF).op("Equals2").if_("pass")
    w.label("name")  # r2 climbs from the entity to the marked clip
    w.push(r2, r3).op("Equals2").if_("rank")
    w.push(0, r2, "_name").op("GetMember").push("toLowerCase").op("CallMethod").store(8).op("Pop")
    w.push(0).store(7).op("Pop")
    w.label("lab")
    w.push(r7, r6).op("Less2", "Not").if_("next")
    w.push(r4, r7).op("GetMember").push(1, r8, "indexOf").op("CallMethod")  # the labels are lower case
    w.push(0).op("Less2", "Not").if_("row")
    w.push(r7).op("Increment").store(7).op("Pop").jump("lab")
    w.label("next")
    w.push(r2, "_parent").op("GetMember").store(2).op("Pop").jump("name")
    # no name: the row is the entity's rank from the top among its visible siblings with text
    w.label("rank")
    w.push(r9, 1)
    g(w, "__MK")
    w.push(UNDEF).op("CallMethod").store(7).push(r6).op("Less2").if_("row")
    w.jump("ret")
    w.label("pass")
    w.push(True).op("Return")
    w.label("row")  # row r7: move the focus there (at most one pass over the rows)
    if DEBUG == 1:
        w.push("row ", r7).op("Add2", "Trace")
    setg(w, "__mh", r1)
    w.label("mv")
    w.push(r1, r5).op("GetMember").store(8).push(r7).op("Equals2").if_("ret")
    w.push(r6).op("Decrement").store(6).push(0).op("Less2").if_("ret")
    w.push(38).push(r8, r7).op("Less2", "Not").if_("key")
    w.op("Pop").push(40)
    w.label("key")
    w.push(1, r1, "HandleKeyDown").op("CallMethod", "Pop").jump("mv")
    w.label("ret")
    w.push(False).op("Return")

    h.label("ret")  # what was passed through takes the mouse again
    h.push(0, r9, "pop").op("CallMethod").store(2).push(UNDEF).op("Equals2").if_("end")
    h.push(r2, "hitTestDisable", False).op("SetMember").jump("ret")
    h.label("end")

    mark("__MR")

    # rank (__MK: entity r1): how many rows are above it among its visible siblings with text,
    # a row counted once per text (menus draw some rows twice, a shadow under the text)
    k = Asm(P)
    k.push(0).store(4).op("Pop")
    k.push(0, "Object").op("NewObject").store(5).push(r1, "text").op("GetMember").push(True).op("SetMember")
    k.push(r1, "_parent").op("GetMember").store(2).op("Enumerate2")
    k.label("en")
    k.store(3).push(NULL).op("Equals2").if_("ret")
    if DEBUG == 3:
        k.push(r2, r3).op("GetMember").store(3).push("_name").op("GetMember")
        for f in ("_x", "_y", "text"):
            k.push(" " + f + "=").op("Add2").push(r3, f).op("GetMember", "Add2")
        k.op("Trace")
    k.push(r2, r3).op("GetMember").store(3).push("text").op("GetMember").store(6).push(UNDEF).op("Equals2").if_("en")
    k.push(r5, r6).op("GetMember").if_("en")  # a text counted already
    k.push(r3, "_visible").op("GetMember", "Not").if_("en")
    k.push(r3, "_y").op("GetMember").push(r1, "_y").op("GetMember", "Less2", "Not").if_("en")
    k.push(r5, r6, True).op("SetMember")
    if DEBUG == 1:
        k.push(r3, "_name").op("GetMember").push(" above").op("Add2", "Trace")
    k.push(r4).op("Increment").store(4).op("Pop").jump("en")
    k.label("ret")
    k.push(r4).op("Return")

    mark("__MK")

    pieces = {
        "__MK": (k, 7, 0x0002 | 0x0008 | 0x0020, ((1, "e"),)),
        "onMouseMove": (h, 10, 0x0002 | 0x0008 | 0x0020, ()),
        "__MF": (t, 4, 0x0001 | 0x0008 | 0x0020 | 0x0040, ()),
        "__MR": (w, 10, 0x0002 | 0x0008 | 0x0020, ((1, "m"), (2, "e"), (3, "c"))),
        "__MU": (u, 3, 0x0001 | 0x0004 | 0x0020, ()),
    }
    if piece in pieces:
        count(piece)
        body, regs, flags, params = pieces[piece]
        a = Asm(P)
        a.push("_global").op("GetVariable").push(piece).function(body, regs, flags, params).op("SetMember")
        return a.bytes()

    count("install")
    # install: run once, in a tag after Control.CMenu's and after __MF's and __MU's
    a = Asm(P)
    setg(a, "gfxExtensions", True)
    # _global listens to the mouse: its onMouseMove / onMouseDown are the hover and the click,
    # looked up at each event (so their tags may come in any order)
    a.push("_global").op("GetVariable").push(1, "Mouse").op("GetVariable").push("addListener").op("CallMethod", "Pop")
    # a press runs the hover too (a screen may have changed under a still cursor)
    a.push("_global").op("GetVariable").push("onMouseDown")
    g(a, "onMouseMove")
    a.op("SetMember")
    # Control.CMenu.prototype.UpdateFocus goes through __MU
    a.push("_global").op("GetVariable").push("__UF")
    cmenu_proto(a)
    a.store(0).push("UpdateFocus").op("GetMember", "SetMember")
    a.push(Reg(0), "UpdateFocus")
    g(a, "__MU")
    a.op("SetMember")
    # the tick: _root.createEmptyMovieClip('__mx', DEPTH).onEnterFrame = __MF
    a.push(DEPTH, "__mx", 2, "_root").op("GetVariable").push("createEmptyMovieClip").op("CallMethod")
    a.push("onEnterFrame")
    g(a, "__MF")
    a.op("SetMember")
    return a.bytes()


PIECES = ["onMouseMove", "__MR", "__MK", "__MF", "__MU", "install"]
ORDERED = {"__MF", "__MU", "onMouseMove"}  # read by install when it runs: in its tag or an earlier one


def pad(n):
    """n bytes of statements that do nothing."""
    if n == 0:
        return b""
    if n >= 6:
        s = "_" * (n - 6)
        return b"\x96" + struct.pack("<H", len(s) + 2) + b"\0" + s.encode() + b"\0" + b"\x17"
    return b"\x17" * n  # Pop at the tag's end, on an empty stack


def defines(m, q, length):
    """The name a class tag defines (`_global.<name>` right after its constant pool), or None."""
    pool = read_pool(m, q + 2)
    if not pool:
        return None
    p = q + 2 + 3 + struct.unpack("<H", m[q + 3:q + 5])[0]
    for ref in range(3):  # Push '_global'; GetVariable; Push <name>
        if m[p] != 0x96:
            return None
        n = struct.unpack("<H", m[p + 1:p + 3])[0]
        if ref == 2 and n == 2 and m[p + 3] == 8:
            return pool[m[p + 4]]
        if ref == 2 and n == 3 and m[p + 3] == 9:
            return pool[struct.unpack("<H", m[p + 4:p + 6])[0]]
        p += 3 + n if ref != 1 else 0
        if ref == 0:
            p += 1 if m[p] == 0x1C else 0
    return None


def candidates(m, movie_off):
    """DoInitAction tags inside one chunk that other edits leave alone, with the bytes their trace
    statements free: (offset, header end, length, freed, after Control.CMenu)."""
    cmenu = m.find(b"::CMenu\0")
    out = []
    for code, p, q, length in movie_tags(m):
        if code != 59 or (movie_off + p) // CHUNK != (movie_off + q + length - 1) // CHUNK:
            continue
        body = bytes(m[q:q + length])
        if any(x in body for x in EXCLUDE_NAMES) or defines(m, q, length) in EXCLUDE_CLASSES:
            continue
        try:
            items = avm1.decode(m, q + 2, q + length)
            freed = avm1.remove_traces(items)
        except ValueError:
            continue
        if freed > 40 and items[0].op == 0x88:
            out.append((p, q, length, freed, p > cmenu))
    return out


def build_tag(m, p, q, tlen, names_of):
    """The tag at p with its traces removed and the pieces in names_of before its End."""
    start, end = q + 2, q + tlen
    items = avm1.decode(m, start, end)
    assert items[-1].kind == "act" and items[-1].op == 0, "no End"
    pool = read_pool(m, start)
    freed = avm1.remove_traces(items)
    # names pushed more than once join the tag's constant pool when that is shorter
    avm1.LITERALS.clear()
    for piece in names_of:
        routine(pool, piece)
    ref = 2 if len(pool) < 256 else 3
    names = []
    for s, uses in sorted(avm1.LITERALS.items(), key=lambda x: -x[1]):
        if len(pool) + len(names) >= 256:
            ref = 3
        if len(s) + 1 + ref * uses < (len(s) + 2) * uses:
            names.append(s)
    old_pool = items[0]
    items[0] = avm1.extend_pool(old_pool, m, names)
    freed -= avm1.size(items[0]) - avm1.size(old_pool)
    code = b"".join(routine(pool + names, piece) for piece in names_of)
    if len(code) > freed:
        return None
    items.insert(len(items) - 1, avm1.Item("new", -1, code + pad(freed - len(code))))
    out = avm1.Out()
    out.copy(m, p, start - p)  # tag header + sprite id
    avm1.encode(items, m, out)
    assert len(out.data) == end - p, (len(out.data), end - p)
    check = avm1.decode(out.data, start - p, len(out.data))  # decodes again
    assert check[-1].op == 0
    return out, len(code), freed


def build(bndl, name, movie_off):
    global FRONT_END
    FRONT_END = name == "front end"
    """Pack the pieces into the movie's tags: install in a tag after Control.CMenu's, the
    functions in that tag or earlier ones. Returns [(tag offset, end, out, code, freed, pieces)]."""
    length = struct.unpack("<I", bndl[movie_off + 4:movie_off + 8])[0]
    m = bytearray(bndl[movie_off:movie_off + length])
    if bytes(m[:3]) != b"GFX" or b"::CMenu\0" not in m:
        raise SystemExit("%s: no GFX movie with Control.CMenu at 0x%X" % (name, movie_off))
    cands = candidates(m, movie_off)
    by_offset = {c[0]: c for c in cands}

    def fits(p, pieces):
        c = by_offset[p]
        return build_tag(m, c[0], c[1], c[2], pieces) is not None

    # install goes in a tag after Control.CMenu's and after (or with, last) every ordered piece:
    # try each such tag, then place the pieces biggest first, backtracking over the tags (biggest
    # room first) that still take them
    funcs = sorted((x for x in PIECES if x != "install"), key=lambda x: -len(routine([], x)))

    def place(trial, i, host):
        if i == len(funcs):
            return trial
        piece = funcs[i]
        for c in sorted((c for c in cands if c[0] <= host or piece not in ORDERED), key=lambda c: -c[3]):
            pieces = [piece] + trial.get(c[0], [])  # install stays last
            if fits(c[0], pieces):
                done = place({**trial, c[0]: pieces}, i + 1, host)
                if done:
                    return done
        return None

    plan = None
    for host in sorted((c for c in cands if c[4]), key=lambda c: -c[3]):
        if fits(host[0], ["install"]):
            plan = place({host[0]: ["install"]}, 0, host[0])
            if plan:
                break
    if plan is None:
        raise SystemExit("%s: the routine does not fit the freed space" % name)
    result = []
    for p, pieces in sorted(plan.items()):
        c = next(c for c in cands if c[0] == p)
        out, code, freed = build_tag(m, c[0], c[1], c[2], pieces)
        result.append((m, p, c[1] + c[2], out, code, freed, pieces))
    return result


def cpp(name, ident, m, p, end, out, code, freed, movie_off):
    lit, lit_ops, pos = bytearray(), [], 0
    for kind, a, b in avm1.ops(out, []):
        n = b - a
        if kind == 0:
            lit_ops.append((0, a - p, b - p))
        else:
            lit_ops.append((1, len(lit), len(lit) + n))
            lit += out.data[pos:pos + n]
        pos += n
    orig = bytes(m[p:end])
    lines = []
    lines.append("    // %s (movie at common.bndl+0x%X): the %s tag at movie +0x%X, %d bytes;" % (name, movie_off, ident, p, end - p))
    lines.append("    // %d bytes of trace statements removed, the routine %d bytes, padding %d." % (freed, code, freed - code))
    lines.append("    constexpr uint8_t k%sLiterals[] = {" % ident)
    for i in range(0, len(lit), 24):
        lines.append("        " + ", ".join("0x%02X" % x for x in lit[i:i + 24]) + ",")
    lines.append("    };")
    lines.append("    constexpr SpanOp k%sOps[] = {" % ident)
    for kind, a, b in lit_ops:
        lines.append("        {%d, 0x%X, 0x%X}," % (kind, a, b))
    lines.append("    };")
    lines.append("    constexpr Span k%s = {\"%s\", {%s}, %d, 0x%016XULL, 0x%016XULL, k%sOps, std::size(k%sOps), k%sLiterals, sizeof(k%sLiterals)};" % (
        ident, name, ", ".join("0x%02X" % x for x in orig[:32]), end - p, fnv1a(orig), fnv1a(bytes(out.data)),
        ident, ident, ident, ident))
    return "\n".join(lines)


def main():
    bndl = open(sys.argv[1], "rb").read()
    print("// Generated by tools/menu_mouse.py from the owner's interface\\common.bndl: the mouse routine for the")
    print("// game's menus (patches/menu_mouse.cpp). Copy / literal operations over the player's own bytes; the")
    print("// literals are the port's code and recomputed sizes and offsets. Anchors are the spans' first 32 bytes.")
    spans = []
    for name, off in TARGETS:
        for m, p, end, out, code, freed, pieces in build(bndl, name, off):
            ident = "".join(w.capitalize() for w in re.split(r"[^A-Za-z]+", name)) + "%X" % p
            print(cpp("%s: %s" % (name, " ".join(pieces)), ident, m, p, end, out, code, freed, off))
            spans.append("&k" + ident)
            sys.stderr.write("%s: %s in the tag at +0x%X (%d bytes): %d of %d freed bytes\n" % (name, " ".join(pieces), p, end - p, code, freed))
    print("    constexpr const Span* kSpans[] = {%s};" % ", ".join(spans))


if __name__ == "__main__":
    main()
