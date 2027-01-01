# ADR-0020: Simplified Chinese text

Game strings and save fields retain their original bytes. At startup the
player's MM6.exe tells the edition by the language Windows' resources are
marked with (its version information's; `data::exeLanguage`), with no text of
the game copied into the code: Simplified Chinese (2052, or 4100 of Singapore)
makes the game use GBK and `lang/zh-CN.json`; any other Windows-1252 and
English (the English MM6.exe's are 1033). Only with no MM6.exe do the texts of
GLOBAL.TXT tell it: more than half of their bytes past the spaces above ASCII
(a double-byte code page) is taken as Chinese. Japanese (1041), Korean (1042)
or Traditional Chinese (1028) editions, if any, would each need their own code
page and fonts.

The Chinese edition's class.txt and NPCPROF.TXT keep English names; its names
are GLOBAL.TXT's, where the exe takes them in either edition: the classes'
from the text `classNamesText` on, the professions' by the exe's table
`professionTexts` (`rules/mm6.json`, mechanics facts, numbers only).

JSON translations remain UTF-8 on disk and are converted to GBK when loaded.
Windows uses code page 936. Other platforms use iconv for GBK conversion.
The original ASCII glyphs stay in use. By default the Chinese glyphs come
from the player's MM6.exe. Its FNT resources 121, 120 and 124 hold 16, 24
and 30 pixel bitmaps in GB2312 order. A missing larger glyph uses the body
font. If the bitmap resources are unavailable, Windows selects a
Chinese TrueType font. Startup fails if neither source is usable.
ChineseFont can force original bitmaps or a Windows family; it is written
to mm6.ini only when set to something other than auto, so an English copy's
file never names it.
A typed name takes each UTF-8 character as the game's code page writes it
(Windows-1252 or GBK), leaving out one it has not.
The settings window's labels that the original's pictures do not hold, drawn
in English in the original's gold capitals (cut from its pictures), are drawn
in a Chinese edition in the font's characters painted with the gold of those
capitals: its colour from top to bottom and its dark edge and shadow, measured
from their pictures (`ui::measureGold`, `ui::paintGold`), the strokes thickened
to theirs. A local build's `--chinese` shows them over any data.
No system font or original game asset is redistributed.
Text measurement, wrapping and editing must respect double-byte boundaries.
English-specific spell text corrections must not alter GBK bytes.

This is a compatibility step, not a migration of game data or saves to Unicode.
Traditional Chinese and other encodings require separate support.
