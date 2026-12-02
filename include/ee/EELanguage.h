// The install's language (src/Empire Earth/Language/EELanguage.cpp; new, not in the original game). The installer
// writes the install's texts of the game's strings, from its Language.dll, as Language\<language>.txt in the data
// root, the language a Windows LANGID in 4 hex digits (0419 Russian, 0412 Korean): the one such file names the
// install's language, as the Language.dll of a translated original did. With none the game is in English, its
// string table's language.
//
// The language decides the game's code page (its text's encoding, Windows' ANSI code page to the original:
// platform/PlatString.h), the resource file's language (UResourceFile::GetLanguage, which the original's Korean
// settings read), the strings' texts (EEModReadGameLanguage) and which Strings\<language>.txt the game and its mods
// read. The Korean and Chinese characters are drawn from the font the installer puts in the data root's Fonts folder
// (Noto Sans CJK): it is each font's fallback for the characters its face lacks, and the face the original's
// translations name (Gulim, SimSun, MingLiU).
#ifndef EE_EELANGUAGE_H
#define EE_EELANGUAGE_H

// Takes the install's language: at the start, in the data root, before any text is made or any string asked for
void EEStartLanguage();

#endif
