// The launcher's texts (see launcherText.h)

#include "launcherText.h"

#include <SDL3/SDL.h>

#include <cstring>

namespace {

struct Texts {
    LauncherText id;
    const char* english;
    const char* spanish;
    const char* french;
};

const Texts kTexts[] = {
    {LauncherText::Games, "GAMES", "JUEGOS", "JEUX"},
    {LauncherText::Pop1Sub, "1989 \xC2\xB7 MS-DOS, Super Nintendo, FM Towns", "1989 \xC2\xB7 MS-DOS, Super Nintendo, FM Towns",
     "1989 \xC2\xB7 MS-DOS, Super Nintendo, FM Towns"},
    {LauncherText::Pop2Sub, "The Shadow and the Flame \xC2\xB7 1993 \xC2\xB7 MS-DOS",
     "The Shadow and the Flame \xC2\xB7 1993 \xC2\xB7 MS-DOS", "The Shadow and the Flame \xC2\xB7 1993 \xC2\xB7 MS-DOS"},
    {LauncherText::VersionLabel, "VERSION", "VERSI\xC3\x93N", "VERSION"},
    {LauncherText::StateReady, "Ready", "Lista", "Pr\xC3\xAAte"},
    {LauncherText::StateNoFolder, "No folder yet", "Falta la carpeta", "Pas de dossier"},
    {LauncherText::StateLater, "Coming later", "M\xC3\xA1s adelante", "Plus tard"},
    {LauncherText::StateCheck, "Check its files", "Revisa sus archivos", "V\xC3\xA9rifiez ses fichiers"},
    {LauncherText::FolderLabel, "FOLDER OF THE ORIGINAL GAME", "CARPETA DEL JUEGO ORIGINAL", "DOSSIER DU JEU ORIGINAL"},
    {LauncherText::FolderNone, "Choose the folder where your copy of the game is",
     "Elige la carpeta donde tienes tu copia del juego", "Choisissez le dossier de votre copie du jeu"},
    {LauncherText::Browse, "Browse\xE2\x80\xA6", "Examinar\xE2\x80\xA6", "Parcourir\xE2\x80\xA6"},
    {LauncherText::ChooseFolderTitle, "Folder of Prince of Persia", "Carpeta de Prince of Persia",
     "Dossier de Prince of Persia"},
    {LauncherText::CheckOk, "Files checked: everything is right", "Archivos comprobados: todo est\xC3\xA1 bien",
     "Fichiers v\xC3\xA9rifi\xC3\xA9s : tout est en ordre"},
    {LauncherText::CheckNone, "No folder yet: press Browse\xE2\x80\xA6 and choose the one of your copy",
     "Todav\xC3\xAD" "a no hay carpeta: pulsa Examinar\xE2\x80\xA6 y elige la de tu copia",
     "Pas encore de dossier : cliquez sur Parcourir\xE2\x80\xA6 et choisissez celui de votre copie"},
    {LauncherText::CheckNotGame, "This folder does not hold the game (PRINCE.EXE is missing)",
     "Esta carpeta no tiene el juego (falta PRINCE.EXE)", "Ce dossier ne contient pas le jeu (PRINCE.EXE manque)"},
    {LauncherText::CheckMissing, "%d files are missing", "Faltan %d archivos", "Il manque %d fichiers"},
    {LauncherText::CheckDifferent, "%d files are not this version's", "%d archivos no son los de esta versi\xC3\xB3n",
     "%d fichiers ne sont pas ceux de cette version"},
    {LauncherText::CheckUnknown, "Not a known version: it may not work well",
     "No es una versi\xC3\xB3n conocida: puede que no funcione bien",
     "Version inconnue : elle risque de mal fonctionner"},
    {LauncherText::DetectedLabel, "VERSION FOUND", "VERSI\xC3\x93N DETECTADA", "VERSION D\xC3\x89TECT\xC3\x89" "E"},
    {LauncherText::DetectedNote, "The launcher recognises it by the files of your folder.",
     "El launcher la reconoce por los archivos de tu carpeta.",
     "Le lanceur la reconna\xC3\xAEt aux fichiers de votre dossier."},
    {LauncherText::Detected13, "MS-DOS 1.3 \xC2\xB7 English", "MS-DOS 1.3 \xC2\xB7 ingl\xC3\xA9s", "MS-DOS 1.3 \xC2\xB7 anglais"},
    {LauncherText::Detected10, "MS-DOS 1.0 \xC2\xB7 English", "MS-DOS 1.0 \xC2\xB7 ingl\xC3\xA9s", "MS-DOS 1.0 \xC2\xB7 anglais"},
    {LauncherText::Detected10Es, "MS-DOS 1.0 \xC2\xB7 Spanish", "MS-DOS 1.0 \xC2\xB7 espa\xC3\xB1ol", "MS-DOS 1.0 \xC2\xB7 espagnol"},
    {LauncherText::CheckNoRom, "This folder does not hold the game's ROM (a .sfc or .smc file)", "Esta carpeta no tiene la ROM del juego (un archivo .sfc o .smc)", "Ce dossier ne contient pas la ROM du jeu (un fichier .sfc ou .smc)"},
    {LauncherText::CheckNoCd, "This folder does not hold the game's CD image (.cue with its .bin, .ccd with its .img, or .iso)",
     "Esta carpeta no tiene la imagen del CD del juego (.cue con su .bin, .ccd con su .img, o .iso)",
     "Ce dossier ne contient pas l'image du CD du jeu (.cue avec son .bin, .ccd avec son .img, ou .iso)"},
    {LauncherText::CheckNoCdMusic, "Files checked, but this image has no CD music (an .iso): the game plays without it",
     "Archivos comprobados, pero esta imagen no tiene la m\xC3\xBAsica del CD (una .iso): el juego suena sin ella",
     "Fichiers v\xC3\xA9rifi\xC3\xA9s, mais cette image n'a pas la musique du CD (une .iso) : le jeu tourne sans elle"},
    {LauncherText::DetectedSnesUsa, "Super Nintendo \xC2\xB7 USA", "Super Nintendo \xC2\xB7 EE. UU.", "Super Nintendo \xC2\xB7 \xC3\x89tats-Unis"},
    {LauncherText::DetectedSnesJapan, "Super Nintendo \xC2\xB7 Japan", "Super Nintendo \xC2\xB7 Jap\xC3\xB3n", "Super Nintendo \xC2\xB7 Japon"},
    {LauncherText::DetectedTownsJapan, "FM Towns \xC2\xB7 Japan", "FM Towns \xC2\xB7 Jap\xC3\xB3n", "FM Towns \xC2\xB7 Japon"},
    {LauncherText::DetectedPop2Dos11, "MS-DOS 1.1 \xC2\xB7 English", "MS-DOS 1.1 \xC2\xB7 ingl\xC3\xA9s", "MS-DOS 1.1 \xC2\xB7 anglais"},
    {LauncherText::DetectedUnknown, "Unknown", "Desconocida", "Inconnue"},
    {LauncherText::DetectedNone, "\xE2\x80\x94", "\xE2\x80\x94", "\xE2\x80\x94"},
    {LauncherText::GameLanguageLabel, "GAME LANGUAGE", "IDIOMA DEL JUEGO", "LANGUE DU JEU"},
    {LauncherText::GameLanguageEnglish, "English (original)", "English (original)", "English (original)"},
    {LauncherText::GameLanguageSpanish, "Espa\xC3\xB1ol (original)", "Espa\xC3\xB1ol (original)", "Espa\xC3\xB1ol (original)"},
    {LauncherText::GameLanguageJapanese, "Japanese (original)", "Japon\xC3\xA9s (original)", "Japonais (original)"},
    {LauncherText::GameLanguageNote, "\"Original\" is your copy's own language; the others are translations (by their authors, named, or the project's).",
     "\"Original\" es el idioma de tu copia; los otros son traducciones (de sus autores, nombrados, o del proyecto).",
     "\"Original\" est la langue de votre copie ; les autres sont des traductions (de leurs auteurs, nomm\xC3\xA9s, ou du projet)."},
    {LauncherText::Play, "PLAY", "JUGAR", "JOUER"},
    {LauncherText::ChooseFolder, "CHOOSE THE FOLDER", "ELIGE LA CARPETA", "CHOISIR LE DOSSIER"},
    {LauncherText::Updates, "Updates", "Actualizaciones", "Mises \xC3\xA0 jour"},
    {LauncherText::About, "About", "Acerca de", "\xC3\x80 propos"},
    {LauncherText::Exit, "Exit", "Salir", "Quitter"},
    {LauncherText::InterfaceLanguage, "Launcher language", "Idioma del launcher", "Langue du lanceur"},
    {LauncherText::UpdateNew, "A new version: %s", "Hay una versi\xC3\xB3n nueva: %s", "Nouvelle version : %s"},
    {LauncherText::UpdateNewText, "You have %s. It downloads and installs itself.",
     "Tienes la %s. Se descarga e instala sola.", "Vous avez la %s. Elle se t\xC3\xA9l\xC3\xA9" "charge et s'installe seule."},
    {LauncherText::Update, "Update", "Actualizar", "Mettre \xC3\xA0 jour"},
    {LauncherText::NotNow, "Not now", "Ahora no", "Plus tard"},
    {LauncherText::UpdateInstalling, "Installing %s\xE2\x80\xA6", "Instalando la %s\xE2\x80\xA6", "Installation de la %s\xE2\x80\xA6"},
    {LauncherText::UpdateDone, "Updated to %s. The launcher will close now: open it again to use the new version.",
     "Actualizado a la %s. El launcher se va a cerrar: vuelve a abrirlo para usar la versi\xC3\xB3n nueva.",
     "Mis \xC3\xA0 jour vers la %s. Le lanceur va se fermer\xC2\xA0: rouvrez-le pour utiliser la nouvelle version."},
    {LauncherText::UpdateFailed, "It could not be installed; nothing was changed.",
     "No se pudo instalar; no se cambi\xC3\xB3 nada.", "Impossible de l'installer ; rien n'a \xC3\xA9t\xC3\xA9 modifi\xC3\xA9."},
    {LauncherText::UpdateChecking, "Looking for a new version\xE2\x80\xA6", "Buscando una versi\xC3\xB3n nueva\xE2\x80\xA6",
     "Recherche d'une nouvelle version\xE2\x80\xA6"},
    {LauncherText::UpdateLatest, "You have the latest version (%s).", "Tienes la \xC3\xBAltima versi\xC3\xB3n (%s).",
     "Vous avez la derni\xC3\xA8re version (%s)."},
    {LauncherText::UpdateCheckFailed, "It could not look for one (no internet?).",
     "No se pudo buscar (\xC2\xBFsin internet?).", "Recherche impossible (pas d'internet ?)."},
    {LauncherText::UpdatesDev, "This is a development build: it does not look for updates.",
     "Esta es una compilaci\xC3\xB3n de desarrollo: no busca actualizaciones.",
     "Ceci est une version de d\xC3\xA9veloppement : elle ne cherche pas de mises \xC3\xA0 jour."},
    {LauncherText::UpdateTitle, "Updates", "Actualizaciones", "Mises \xC3\xA0 jour"},
    {LauncherText::Close, "Close", "Cerrar", "Fermer"},
    {LauncherText::CloseLauncher, "Close the launcher", "Cerrar el launcher", "Fermer le lanceur"},
    {LauncherText::AboutText,
     "A new engine, made from scratch, to play the classic Prince of Persia games well on modern computers. It includes no "
     "file of the games: everyone plays with their own copy.\n\nPrince of Persia \xC2\xA9 Jordan Mechner. Made with SDL, "
     "Dear ImGui and Nuked OPL3, and the Inter and Cinzel fonts (SIL Open Font License).",
     "Un motor nuevo, hecho desde cero, para jugar bien los Prince of Persia cl\xC3\xA1sicos en equipos modernos. No incluye "
     "ning\xC3\xBAn archivo de los juegos: cada uno juega con su propia copia.\n\nPrince of Persia \xC2\xA9 Jordan Mechner. "
     "Hecho con SDL, Dear ImGui y Nuked OPL3, y las letras Inter y Cinzel (SIL Open Font License).",
     "Un nouveau moteur, \xC3\xA9" "crit de z\xC3\xA9ro, pour bien jouer aux Prince of Persia classiques sur les ordinateurs "
     "modernes. Il ne contient aucun fichier des jeux : chacun joue avec sa propre copie.\n\nPrince of Persia \xC2\xA9 "
     "Jordan Mechner. R\xC3\xA9" "alis\xC3\xA9 avec SDL, Dear ImGui et Nuked OPL3, et les polices Inter et Cinzel (SIL Open "
     "Font License)."},
    {LauncherText::WarningTitle, "Some files are not right", "Hay archivos que no est\xC3\xA1n bien",
     "Certains fichiers ne sont pas corrects"},
    {LauncherText::WarningText, "Files are missing or are not this version's. The game may fail.",
     "Faltan archivos o no son los de esta versi\xC3\xB3n. El juego puede fallar.",
     "Des fichiers manquent ou ne sont pas ceux de cette version. Le jeu peut \xC3\xA9" "chouer."},
    {LauncherText::PlayAnyway, "Play anyway", "Jugar igualmente", "Jouer quand m\xC3\xAAme"},
    {LauncherText::Cancel, "Cancel", "Cancelar", "Annuler"},
    {LauncherText::NotStarted, "The game could not be started (PrinceOfPersia.exe, next to the launcher).",
     "No se pudo abrir el juego (PrinceOfPersia.exe, junto al launcher).",
     "Impossible de lancer le jeu (PrinceOfPersia.exe, \xC3\xA0 c\xC3\xB4t\xC3\xA9 du lanceur)."},
    {LauncherText::HeroDosYear, "1990 \xC2\xB7 Br\xC3\xB8" "derbund \xC2\xB7 PC", "1990 \xC2\xB7 Br\xC3\xB8" "derbund \xC2\xB7 PC",
     "1990 \xC2\xB7 Br\xC3\xB8" "derbund \xC2\xB7 PC"},
    {LauncherText::HeroDosText,
     "The original version for the PC. In the game you choose the graphics (VGA, EGA, CGA, Tandy or Hercules) and the sound "
     "(AdLib, Sound Blaster, MT-32, Tandy, Game Blaster or the PC speaker).",
     "La versi\xC3\xB3n original para PC. Dentro del juego eliges los gr\xC3\xA1" "ficos (VGA, EGA, CGA, Tandy o Hercules) y el "
     "sonido (AdLib, Sound Blaster, MT-32, Tandy, Game Blaster o el altavoz del PC).",
     "La version originale pour PC. Dans le jeu, vous choisissez les graphismes (VGA, EGA, CGA, Tandy ou Hercules) et le son "
     "(AdLib, Sound Blaster, MT-32, Tandy, Game Blaster ou le haut-parleur du PC)."},
    {LauncherText::HeroSnesYear, "1992 \xC2\xB7 console", "1992 \xC2\xB7 consola", "1992 \xC2\xB7 console"},
    {LauncherText::HeroSnesText,
     "A remade version, with more levels, other scenery and its own music. It will be played with your own copy.",
     "Una versi\xC3\xB3n rehecha, con m\xC3\xA1s niveles, otros decorados y su propia m\xC3\xBAsica. Se jugar\xC3\xA1 con la copia "
     "que tengas.",
     "Une version refaite, avec plus de niveaux, d'autres d\xC3\xA9" "cors et sa propre musique. Elle se jouera avec votre copie."},
    {LauncherText::HeroFmtYear, "Fujitsu's Japanese computer", "ordenador japon\xC3\xA9s de Fujitsu",
     "ordinateur japonais de Fujitsu"},
    {LauncherText::HeroFmtText, "Its own version, with its graphics and its music. It will be played with your own copy.",
     "Su propia versi\xC3\xB3n, con sus gr\xC3\xA1" "ficos y su m\xC3\xBAsica. Se jugar\xC3\xA1 con la copia que tengas.",
     "Sa propre version, avec ses graphismes et sa musique. Elle se jouera avec votre copie."},
    {LauncherText::HeroPop2Year, "1993 \xC2\xB7 Br\xC3\xB8" "derbund \xC2\xB7 PC", "1993 \xC2\xB7 Br\xC3\xB8" "derbund \xC2\xB7 PC",
     "1993 \xC2\xB7 Br\xC3\xB8" "derbund \xC2\xB7 PC"},
    {LauncherText::HeroPop2Text,
     "The Shadow and the Flame: the whole game, from the presentation to the ending. It is played with your own "
     "copy (the game's folder or the image of its CD).",
     "The Shadow and the Flame: el juego entero, de la presentaci\xC3\xB3n al final. Se juega con tu propia copia "
     "(la carpeta del juego o la imagen de su CD).",
     "The Shadow and the Flame : le jeu complet, de la pr\xC3\xA9sentation \xC3\xA0 la fin. Il se joue avec votre propre "
     "copie (le dossier du jeu ou l'image de son CD)."},
    {LauncherText::PictureLater, "Its title screen will show here once you choose the folder",
     "Aqu\xC3\xAD saldr\xC3\xA1 su pantalla de t\xC3\xADtulo cuando elijas la carpeta",
     "Son \xC3\xA9" "cran titre s'affichera ici quand vous choisirez le dossier"},
    {LauncherText::PictureSoon, "This version will come later", "Esta versi\xC3\xB3n llegar\xC3\xA1 m\xC3\xA1s adelante",
     "Cette version viendra plus tard"},
    {LauncherText::PictureLoading, "Loading its title screen\xE2\x80\xA6",
     "Cargando su pantalla de t\xC3\xADtulo\xE2\x80\xA6", "Chargement de son \xC3\xA9" "cran titre\xE2\x80\xA6"},
    {LauncherText::Importing, "Copying the game into the app\xE2\x80\xA6", "Copiando el juego a la app\xE2\x80\xA6",
     "Copie du jeu dans l'application\xE2\x80\xA6"},
    {LauncherText::ImportFailed, "The folder could not be copied (is it empty?).",
     "No se pudo copiar la carpeta (\xC2\xBF" "est\xC3\xA1 vac\xC3\xAD" "a?).",
     "Le dossier n'a pas pu \xC3\xAAtre copi\xC3\xA9 (est-il vide\xC2\xA0?)."},
};
static_assert(sizeof(kTexts) / sizeof(kTexts[0]) == size_t(LauncherText::Count), "one entry for each text");

// Portuguese and Russian, in the same order (written as UTF-8)
struct MoreTexts {
    LauncherText id;
    const char* portuguese;
    const char* russian;
};

const MoreTexts kMoreTexts[] = {
    {LauncherText::Games, "JOGOS", "ИГРЫ"},
    {LauncherText::Pop1Sub, "1989 · MS-DOS, Super Nintendo, FM Towns", "1989 · MS-DOS, Super Nintendo, FM Towns"},
    {LauncherText::Pop2Sub, "The Shadow and the Flame · 1993 · MS-DOS", "The Shadow and the Flame · 1993 · MS-DOS"},
    {LauncherText::VersionLabel, "VERSÃO", "ВЕРСИЯ"},
    {LauncherText::StateReady, "Pronta", "Готова"},
    {LauncherText::StateNoFolder, "Falta a pasta", "Нет папки"},
    {LauncherText::StateLater, "Mais tarde", "Позже"},
    {LauncherText::StateCheck, "Verifique os arquivos", "Проверьте файлы"},
    {LauncherText::FolderLabel, "PASTA DO JOGO ORIGINAL", "ПАПКА ОРИГИНАЛЬНОЙ ИГРЫ"},
    {LauncherText::FolderNone, "Escolha a pasta onde está a sua cópia do jogo", "Выберите папку, где лежит ваша копия игры"},
    {LauncherText::Browse, "Procurar…", "Обзор…"},
    {LauncherText::ChooseFolderTitle, "Pasta do Prince of Persia", "Папка Prince of Persia"},
    {LauncherText::CheckOk, "Arquivos verificados: está tudo certo", "Файлы проверены: всё в порядке"},
    {LauncherText::CheckNone, "Ainda sem pasta: clique em Procurar… e escolha a da sua cópia",
     "Папка не выбрана: нажмите «Обзор…» и выберите папку вашей копии"},
    {LauncherText::CheckNotGame, "Esta pasta não contém o jogo (falta o PRINCE.EXE)",
     "В этой папке нет игры (нет PRINCE.EXE)"},
    {LauncherText::CheckMissing, "Faltam %d arquivos", "Не хватает файлов: %d"},
    {LauncherText::CheckDifferent, "%d arquivos não são desta versão", "Файлы не этой версии: %d"},
    {LauncherText::CheckUnknown, "Versão desconhecida: pode não funcionar bem", "Неизвестная версия: может работать плохо"},
    {LauncherText::DetectedLabel, "VERSÃO DETECTADA", "НАЙДЕННАЯ ВЕРСИЯ"},
    {LauncherText::DetectedNote, "O launcher a reconhece pelos arquivos da sua pasta.",
     "Лаунчер узнаёт её по файлам в вашей папке."},
    {LauncherText::Detected13, "MS-DOS 1.3 · inglês", "MS-DOS 1.3 · английская"},
    {LauncherText::Detected10, "MS-DOS 1.0 · inglês", "MS-DOS 1.0 · английская"},
    {LauncherText::Detected10Es, "MS-DOS 1.0 · espanhol", "MS-DOS 1.0 · испанская"},
    {LauncherText::CheckNoRom, "Esta pasta não contém a ROM do jogo (um arquivo .sfc ou .smc)", "В этой папке нет ROM игры (файла .sfc или .smc)"},
    {LauncherText::CheckNoCd, "Esta pasta não contém a imagem do CD do jogo (.cue com o seu .bin, .ccd com o seu .img, ou .iso)",
     "В этой папке нет образа диска игры (.cue с его .bin, .ccd с его .img или .iso)"},
    {LauncherText::CheckNoCdMusic, "Arquivos verificados, mas esta imagem não tem a música do CD (um .iso): o jogo roda sem ela",
     "Файлы проверены, но в этом образе нет музыки CD (это .iso): игра пойдёт без неё"},
    {LauncherText::DetectedSnesUsa, "Super Nintendo · EUA", "Super Nintendo · США"},
    {LauncherText::DetectedSnesJapan, "Super Nintendo · Japão", "Super Nintendo · Япония"},
    {LauncherText::DetectedTownsJapan, "FM Towns · Japão", "FM Towns · Япония"},
    {LauncherText::DetectedPop2Dos11, "MS-DOS 1.1 · inglês", "MS-DOS 1.1 · английская"},
    {LauncherText::DetectedUnknown, "Desconhecida", "Неизвестная"},
    {LauncherText::DetectedNone, "—", "—"},
    {LauncherText::GameLanguageLabel, "IDIOMA DO JOGO", "ЯЗЫК ИГРЫ"},
    {LauncherText::GameLanguageEnglish, "English (original)", "English (оригинал)"},
    {LauncherText::GameLanguageSpanish, "Español (original)", "Español (оригинал)"},
    {LauncherText::GameLanguageJapanese, "Japonês (original)", "Японский (оригинал)"},
    {LauncherText::GameLanguageNote, "\"Original\" é o idioma da sua cópia; os outros são traduções (dos seus autores, nomeados, ou do projeto).",
     "«Оригинал» — язык вашей копии; остальные — переводы (их авторов, указанных, или проекта)."},
    {LauncherText::Play, "JOGAR", "ИГРАТЬ"},
    {LauncherText::ChooseFolder, "ESCOLHER A PASTA", "ВЫБРАТЬ ПАПКУ"},
    {LauncherText::Updates, "Atualizações", "Обновления"},
    {LauncherText::About, "Sobre", "О программе"},
    {LauncherText::Exit, "Sair", "Выход"},
    {LauncherText::InterfaceLanguage, "Idioma do launcher", "Язык лаунчера"},
    {LauncherText::UpdateNew, "Nova versão: %s", "Новая версия: %s"},
    {LauncherText::UpdateNewText, "Você tem a %s. Ela se baixa e se instala sozinha.",
     "У вас версия %s. Новая скачается и установится сама."},
    {LauncherText::Update, "Atualizar", "Обновить"},
    {LauncherText::NotNow, "Agora não", "Не сейчас"},
    {LauncherText::UpdateInstalling, "Instalando a %s…", "Установка %s…"},
    {LauncherText::UpdateDone, "Atualizado para a %s. O launcher vai fechar: abra-o de novo para usar a versão nova.",
     "Обновлено до %s. Лаунчер закроется: откройте его снова, чтобы пользоваться новой версией."},
    {LauncherText::UpdateFailed, "Não foi possível instalar; nada foi alterado.", "Не удалось установить; ничего не изменено."},
    {LauncherText::UpdateChecking, "Procurando uma nova versão…", "Поиск новой версии…"},
    {LauncherText::UpdateLatest, "Você tem a versão mais recente (%s).", "У вас последняя версия (%s)."},
    {LauncherText::UpdateCheckFailed, "Não foi possível procurar (sem internet?).", "Не удалось проверить (нет интернета?)."},
    {LauncherText::UpdatesDev, "Esta é uma versão de desenvolvimento: não procura atualizações.",
     "Это сборка для разработки: она не ищет обновления."},
    {LauncherText::UpdateTitle, "Atualizações", "Обновления"},
    {LauncherText::Close, "Fechar", "Закрыть"},
    {LauncherText::CloseLauncher, "Fechar o launcher", "Закрыть лаунчер"},
    {LauncherText::AboutText,
     "Um motor novo, feito do zero, para jogar bem os Prince of Persia clássicos nos computadores modernos. "
     "Não inclui nenhum arquivo dos jogos: cada um joga com a sua própria cópia.\n\n"
     "Prince of Persia © Jordan Mechner. Feito com SDL, Dear ImGui e Nuked OPL3, e as fontes Inter e Cinzel "
     "(SIL Open Font License).",
     "Новый движок, написанный с нуля, чтобы хорошо играть в классические Prince of Persia на современных "
     "компьютерах. В нём нет файлов игр: каждый играет со своей копией.\n\n"
     "Prince of Persia © Jordan Mechner. Сделано с SDL, Dear ImGui и Nuked OPL3, шрифты Inter и Cinzel "
     "(SIL Open Font License)."},
    {LauncherText::WarningTitle, "Alguns arquivos não estão certos", "Некоторые файлы не в порядке"},
    {LauncherText::WarningText, "Faltam arquivos ou não são desta versão. O jogo pode falhar.",
     "Не хватает файлов или они не этой версии. Игра может не работать."},
    {LauncherText::PlayAnyway, "Jogar mesmo assim", "Всё равно играть"},
    {LauncherText::Cancel, "Cancelar", "Отмена"},
    {LauncherText::NotStarted, "Não foi possível iniciar o jogo (PrinceOfPersia.exe, ao lado do launcher).",
     "Не удалось запустить игру (PrinceOfPersia.exe рядом с лаунчером)."},
    {LauncherText::HeroDosYear, "1990 · Brøderbund · PC", "1990 · Brøderbund · PC"},
    {LauncherText::HeroDosText,
     "A versão original para PC. No jogo você escolhe os gráficos (VGA, EGA, CGA, Tandy ou Hercules) e o som "
     "(AdLib, Sound Blaster, MT-32, Tandy, Game Blaster ou o alto-falante do PC).",
     "Оригинальная версия для PC. В игре можно выбрать графику (VGA, EGA, CGA, Tandy или Hercules) и звук "
     "(AdLib, Sound Blaster, MT-32, Tandy, Game Blaster или динамик PC)."},
    {LauncherText::HeroSnesYear, "1992 · console", "1992 · консоль"},
    {LauncherText::HeroSnesText, "Uma versão refeita, com mais fases, outros cenários e música própria. Será jogada com a sua cópia.",
     "Переделанная версия: больше уровней, другие декорации и своя музыка. Играть — с вашей копией."},
    {LauncherText::HeroFmtYear, "computador japonês da Fujitsu", "японский компьютер Fujitsu"},
    {LauncherText::HeroFmtText, "Uma versão própria, com seus gráficos e sua música. Será jogada com a sua cópia.",
     "Своя версия, со своей графикой и музыкой. Играть — с вашей копией."},
    {LauncherText::HeroPop2Year, "1993 · Brøderbund · PC", "1993 · Brøderbund · PC"},
    {LauncherText::HeroPop2Text,
     "The Shadow and the Flame: o jogo inteiro, da apresentação ao final. Joga-se com a sua cópia (a pasta do "
     "jogo ou a imagem do seu CD).",
     "The Shadow and the Flame: вся игра, от вступления до финала. Играть — с вашей копией (папка игры или "
     "образ её CD)."},
    {LauncherText::PictureLater, "A tela de título aparecerá aqui quando você escolher a pasta",
     "Здесь появится титульный экран, когда вы выберете папку"},
    {LauncherText::PictureSoon, "Esta versão virá mais tarde", "Эта версия появится позже"},
    {LauncherText::PictureLoading, "Carregando a tela de título…", "Загрузка титульного экрана…"},
    {LauncherText::Importing, "Copiando o jogo para o aplicativo…", "Игра копируется в приложение…"},
    {LauncherText::ImportFailed, "Não foi possível copiar a pasta (está vazia?).",
     "Не удалось скопировать папку (она пуста?)."},
};

static_assert(sizeof(kMoreTexts) / sizeof(kMoreTexts[0]) == size_t(LauncherText::Count), "one entry for each text");

// German, in the same order (written as UTF-8)
struct GermanText {
    LauncherText id;
    const char* german;
};

const GermanText kGermanTexts[] = {
    {LauncherText::Games, "SPIELE"},
    {LauncherText::Pop1Sub, "1989 · MS-DOS, Super Nintendo, FM Towns"},
    {LauncherText::Pop2Sub, "The Shadow and the Flame · 1993 · MS-DOS"},
    {LauncherText::VersionLabel, "VERSION"},
    {LauncherText::StateReady, "Bereit"},
    {LauncherText::StateNoFolder, "Ordner fehlt"},
    {LauncherText::StateLater, "Später"},
    {LauncherText::StateCheck, "Dateien prüfen"},
    {LauncherText::FolderLabel, "ORDNER DES ORIGINALSPIELS"},
    {LauncherText::FolderNone, "Wähle den Ordner, in dem deine Kopie des Spiels liegt"},
    {LauncherText::Browse, "Durchsuchen…"},
    {LauncherText::ChooseFolderTitle, "Ordner von Prince of Persia"},
    {LauncherText::CheckOk, "Dateien geprüft: alles in Ordnung"},
    {LauncherText::CheckNone, "Noch kein Ordner: klicke auf Durchsuchen… und wähle den deiner Kopie"},
    {LauncherText::CheckNotGame, "Dieser Ordner enthält das Spiel nicht (PRINCE.EXE fehlt)"},
    {LauncherText::CheckMissing, "%d Dateien fehlen"},
    {LauncherText::CheckDifferent, "%d Dateien gehören nicht zu dieser Version"},
    {LauncherText::CheckUnknown, "Unbekannte Version: sie läuft vielleicht nicht gut"},
    {LauncherText::DetectedLabel, "ERKANNTE VERSION"},
    {LauncherText::DetectedNote, "Der Launcher erkennt sie an den Dateien deines Ordners."},
    {LauncherText::Detected13, "MS-DOS 1.3 · Englisch"},
    {LauncherText::Detected10, "MS-DOS 1.0 · Englisch"},
    {LauncherText::Detected10Es, "MS-DOS 1.0 · Spanisch"},
    {LauncherText::CheckNoRom, "Dieser Ordner enthält die ROM des Spiels nicht (eine .sfc- oder .smc-Datei)"},
    {LauncherText::CheckNoCd, "Dieser Ordner enthält das CD-Abbild des Spiels nicht (.cue mit .bin, .ccd mit .img oder .iso)"},
    {LauncherText::CheckNoCdMusic, "Dateien geprüft, aber diesem Abbild fehlt die CD-Musik (eine .iso): das Spiel läuft ohne sie"},
    {LauncherText::DetectedSnesUsa, "Super Nintendo · USA"},
    {LauncherText::DetectedSnesJapan, "Super Nintendo · Japan"},
    {LauncherText::DetectedTownsJapan, "FM Towns · Japan"},
    {LauncherText::DetectedPop2Dos11, "MS-DOS 1.1 · Englisch"},
    {LauncherText::DetectedUnknown, "Unbekannt"},
    {LauncherText::DetectedNone, "—"},
    {LauncherText::GameLanguageLabel, "SPRACHE DES SPIELS"},
    {LauncherText::GameLanguageEnglish, "English (Original)"},
    {LauncherText::GameLanguageSpanish, "Español (Original)"},
    {LauncherText::GameLanguageJapanese, "Japanisch (Original)"},
    {LauncherText::GameLanguageNote, "\"Original\" ist die Sprache deiner Kopie; die anderen sind Übersetzungen (ihrer genannten Autoren oder des Projekts)."},
    {LauncherText::Play, "SPIELEN"},
    {LauncherText::ChooseFolder, "ORDNER WÄHLEN"},
    {LauncherText::Updates, "Updates"},
    {LauncherText::About, "Über"},
    {LauncherText::Exit, "Beenden"},
    {LauncherText::InterfaceLanguage, "Sprache des Launchers"},
    {LauncherText::UpdateNew, "Neue Version: %s"},
    {LauncherText::UpdateNewText, "Du hast die %s. Die neue lädt und installiert sich selbst."},
    {LauncherText::Update, "Aktualisieren"},
    {LauncherText::NotNow, "Nicht jetzt"},
    {LauncherText::UpdateInstalling, "%s wird installiert…"},
    {LauncherText::UpdateDone, "Auf %s aktualisiert. Der Launcher wird jetzt geschlossen: öffne ihn erneut, um die neue Version zu nutzen."},
    {LauncherText::UpdateFailed, "Die Installation war nicht möglich; nichts wurde geändert."},
    {LauncherText::UpdateChecking, "Suche nach einer neuen Version…"},
    {LauncherText::UpdateLatest, "Du hast die neueste Version (%s)."},
    {LauncherText::UpdateCheckFailed, "Die Suche war nicht möglich (kein Internet?)."},
    {LauncherText::UpdatesDev, "Dies ist eine Entwicklerversion: sie sucht nicht nach Updates."},
    {LauncherText::UpdateTitle, "Updates"},
    {LauncherText::Close, "Schließen"},
    {LauncherText::CloseLauncher, "Launcher schließen"},
    {LauncherText::AboutText,
     "Eine neue Engine, von Grund auf neu geschrieben, um die klassischen Prince-of-Persia-Spiele gut auf modernen "
     "Computern zu spielen. Sie enthält keine Datei der Spiele: Jeder spielt mit seiner eigenen Kopie.\n\n"
     "Prince of Persia © Jordan Mechner. Erstellt mit SDL, Dear ImGui und Nuked OPL3 sowie den Schriften Inter und Cinzel "
     "(SIL Open Font License)."},
    {LauncherText::WarningTitle, "Einige Dateien stimmen nicht"},
    {LauncherText::WarningText, "Dateien fehlen oder gehören nicht zu dieser Version. Das Spiel kann fehlschlagen."},
    {LauncherText::PlayAnyway, "Trotzdem spielen"},
    {LauncherText::Cancel, "Abbrechen"},
    {LauncherText::NotStarted, "Das Spiel konnte nicht gestartet werden (PrinceOfPersia.exe, neben dem Launcher)."},
    {LauncherText::HeroDosYear, "1990 · Brøderbund · PC"},
    {LauncherText::HeroDosText, "Die Originalversion für den PC. Im Spiel wählst du die Grafik (VGA, EGA, CGA, Tandy oder Hercules) und den Ton (AdLib, Sound Blaster, MT-32, Tandy, Game Blaster oder den PC-Lautsprecher)."},
    {LauncherText::HeroSnesYear, "1992 · Konsole"},
    {LauncherText::HeroSnesText, "Eine neu gemachte Version mit mehr Levels, anderen Kulissen und eigener Musik. Gespielt wird mit deiner eigenen Kopie."},
    {LauncherText::HeroFmtYear, "Fujitsus japanischer Computer"},
    {LauncherText::HeroFmtText, "Eine eigene Version mit ihrer Grafik und ihrer Musik. Gespielt wird mit deiner eigenen Kopie."},
    {LauncherText::HeroPop2Year, "1993 · Brøderbund · PC"},
    {LauncherText::HeroPop2Text,
     "The Shadow and the Flame: das ganze Spiel, von der Einleitung bis zum Ende. Gespielt wird mit deiner "
     "eigenen Kopie (dem Spielordner oder dem Abbild seiner CD)."},
    {LauncherText::PictureLater, "Hier erscheint der Titelbildschirm, sobald du den Ordner wählst"},
    {LauncherText::PictureSoon, "Diese Version kommt später"},
    {LauncherText::PictureLoading, "Titelbildschirm wird geladen…"},
    {LauncherText::Importing, "Das Spiel wird in die App kopiert…"},
    {LauncherText::ImportFailed, "Der Ordner konnte nicht kopiert werden (ist er leer?)."},
};

static_assert(sizeof(kGermanTexts) / sizeof(kGermanTexts[0]) == size_t(LauncherText::Count), "one entry for each text");

} // namespace

const char* launcherText(LauncherLanguage language, LauncherText text)
{
    const Texts* found = &kTexts[0];
    for (const Texts& t : kTexts)
        if (t.id == text)
            found = &t;
    const Texts& t = *found;
    if (language == LauncherLanguage::German) {
        for (const GermanText& g : kGermanTexts) {
            if (g.id == text)
                return g.german;
        }
    }
    if (language == LauncherLanguage::Portuguese || language == LauncherLanguage::Russian) {
        for (const MoreTexts& m : kMoreTexts) {
            if (m.id == text)
                return language == LauncherLanguage::Portuguese ? m.portuguese : m.russian;
        }
    }
    switch (language) {
    case LauncherLanguage::Spanish: return t.spanish;
    case LauncherLanguage::French: return t.french;
    default: return t.english;
    }
}

const char* languageName(LauncherLanguage language)
{
    switch (language) {
    case LauncherLanguage::Spanish: return "Espa\xC3\xB1ol";
    case LauncherLanguage::French: return "Fran\xC3\xA7" "ais";
    case LauncherLanguage::Portuguese: return "Português";
    case LauncherLanguage::German: return "Deutsch";
    case LauncherLanguage::Russian: return "Русский";
    default: return "English";
    }
}

const char* languageCode(LauncherLanguage language)
{
    switch (language) {
    case LauncherLanguage::Spanish: return "es";
    case LauncherLanguage::French: return "fr";
    case LauncherLanguage::Portuguese: return "pt";
    case LauncherLanguage::German: return "de";
    case LauncherLanguage::Russian: return "ru";
    default: return "en";
    }
}

LauncherLanguage systemLanguage()
{
    int count = 0;
    SDL_Locale** locales = SDL_GetPreferredLocales(&count);
    LauncherLanguage language = LauncherLanguage::English;
    for (int i = 0; locales && i < count && locales[i]; ++i) {
        const char* code = locales[i]->language;
        if (std::strcmp(code, "es") == 0) {
            language = LauncherLanguage::Spanish;
            break;
        }
        if (std::strcmp(code, "fr") == 0) {
            language = LauncherLanguage::French;
            break;
        }
        if (std::strcmp(code, "pt") == 0) {
            language = LauncherLanguage::Portuguese;
            break;
        }
        if (std::strcmp(code, "de") == 0) {
            language = LauncherLanguage::German;
            break;
        }
        if (std::strcmp(code, "ru") == 0) {
            language = LauncherLanguage::Russian;
            break;
        }
        if (std::strcmp(code, "en") == 0)
            break;
    }
    SDL_free(locales);
    return language;
}
