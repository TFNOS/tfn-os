# RECIPES: the tools

The order (from the folder `apps/recipes`):

1. `tools/dishes_a.py`, `tools/dishes_b.py`: the recipes (plain Python data, Hebrew text). `SCHEMA.md` gives the
   format and the rules of each field.
2. `python tools/mk_data.py`: checks the data (the keys, the units, the lengths, no brackets) and writes `rc_data.c`.
3. `python tools/mk_font.py`: writes `rc_font.c` (the Rubik atlases of the app, kfont_t form) from
   `Rubik-VariableFont_wght.ttf` (SIL Open Font License 1.1).
4. `python tools/mk_pack.py <photos folder> <out>/recipes`: the data pack of the SD card. The photos folder has
   `photos.json` (for each dish id and each technique code: the file, the author, the licence, the source page, the
   focus point) and the photo files. It writes the RCP1 pictures at the size of each place of each layout, `pack.txt`
   and `SOURCES.md` (the credits). The pack goes to `/sdcard/recipes/` (the manager `api/sd/put`, or the store data:
   `sdk/tools/store_data.py`).
5. `python libs/tfsfx/mk_sfx_c.py apps/recipes/sfx apps/recipes/rc_sfx RC tap ok whoosh sparkle win`: the sound
   effects in the app file (`sfx/SOURCES.md`: all CC0).
