#pragma once

// The launcher's texts in its languages (UTF-8). The games' own languages are
// another thing: the launcher only keeps which one each game uses.

enum class LauncherLanguage { English, Spanish, French, Portuguese, German, Russian, Count };

enum class LauncherText {
    Games, Pop1Sub, Pop2Sub, VersionLabel,
    StateReady, StateNoFolder, StateLater, StateCheck,
    FolderLabel, FolderNone, Browse, ChooseFolderTitle,
    CheckOk, CheckNone, CheckNotGame, CheckMissing, CheckDifferent, CheckUnknown, CheckNoRom, CheckNoCd, CheckNoCdMusic,
    DetectedLabel, DetectedNote, Detected13, Detected10, Detected10Es, DetectedSnesUsa, DetectedSnesJapan, DetectedTownsJapan, DetectedPop2Dos11, DetectedUnknown, DetectedNone,
    GameLanguageLabel, GameLanguageEnglish, GameLanguageSpanish, GameLanguageJapanese, GameLanguageNote,
    Play, ChooseFolder, Updates, About, Exit, InterfaceLanguage,
    UpdateNew, UpdateNewText, Update, NotNow, UpdateInstalling, UpdateDone, UpdateFailed,
    UpdateChecking, UpdateLatest, UpdateCheckFailed, UpdatesDev, UpdateTitle, Close, CloseLauncher,
    AboutText, WarningTitle, WarningText, PlayAnyway, Cancel, NotStarted,
    HeroDosYear, HeroDosText, HeroSnesYear, HeroSnesText, HeroFmtYear, HeroFmtText,
    HeroPop2Year, HeroPop2Text, PictureLater, PictureSoon, PictureLoading,
    Importing, ImportFailed,
    Count
};

// The text in that language
const char* launcherText(LauncherLanguage language, LauncherText text);
// The language's own name ("Español")
const char* languageName(LauncherLanguage language);
// Its short name in launcher.ini ("es")
const char* languageCode(LauncherLanguage language);
// The language of Windows (or the system), if the launcher has it; else English
LauncherLanguage systemLanguage();
