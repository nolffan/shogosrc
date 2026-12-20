# Bugs in the retail game

Bugs in *Shogo: Mobile Armor Division* 2.2 (build 2.2.14) as it shipped,
found while it is rebuilt. Each is a mistake in the code that a source
change can fix. This is a living list: add a bug when it is found, in the
format below, whether or not it is fixed yet.

The legacy build reproduces every one of them, on purpose: to compile to
the retail machine code is to compile its mistakes too. They are fixed in
the **modern build** (the `SHOGOSRC_MODERN` define; `MODERN.md`): each fix
goes behind `#ifdef SHOGOSRC_MODERN`, with the retail code kept in the
`#else`, so the legacy build does not change and still matches (`make
progress`).

An entry that is fixed says so under its heading, with the file the fix
is in and its `MODERN.md` id. An entry that is not fixed says why, or
which part of the tree it waits for.

The game code is Monolith's source release (2.2); the engine is a
reconstruction (`docs/PLAN.md`). An entry is listed only where our
function is byte-identical to the retail one at the address it names, or
where the source release's code is the code that shipped: it tells what
the retail code does, not a guess. Addresses are those of the retail
images (`build/reference.sh` extracts them into `out/reference/`).

Blood II has the same engine generation (`../blood2src`): check its bugs
against Shogo's binaries before listing them here.

**Fixed so far** (in the modern build): none yet.

## Format

```
### <What goes wrong, as a player or a programmer would say it>

<binary> <address> (<function>, <source file>). What the code does, and
what it should do; how it shows in the game, if it does.

Fixed in the modern build: <file>, MODERN.md <id>. (Or: not fixed, because ...)
```

## The bugs

(none listed yet)

## Known from the 2.2 release notes

Monolith's notes (`READTHIS.txt` in the patch) name known problems of
2.2. They are leads, not entries: each becomes an entry when the code
that causes it is found.

(none examined yet)
