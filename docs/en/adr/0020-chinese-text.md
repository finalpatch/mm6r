# ADR-0020: Simplified Chinese text

Game strings and save fields retain their original bytes. At startup, a match
for any of the Simplified Chinese labels in GLOBAL.TXT rows 1, 3 or 5 selects
GBK and `lang/zh-CN.json`. Otherwise the game uses Windows-1252 and English.

JSON translations remain UTF-8 on disk and are converted to GBK when loaded.
Windows uses code page 936. Other platforms use iconv for GBK conversion.
The original ASCII glyphs stay in use. By default the Chinese glyphs come
from the player's MM6.exe. Its FNT resources 121, 120 and 124 hold 16, 24
and 30 pixel bitmaps in GB2312 order. A missing larger glyph uses the body
font. If the bitmap resources are unavailable, Windows selects a
Chinese TrueType font. Startup fails if neither source is usable.
ChineseFont can force original bitmaps or a Windows family.
No system font or original game asset is redistributed.
Text measurement, wrapping and editing must respect double-byte boundaries.
English-specific spell text corrections must not alter GBK bytes.

This is a compatibility step, not a migration of game data or saves to Unicode.
Traditional Chinese and other encodings require separate support.
