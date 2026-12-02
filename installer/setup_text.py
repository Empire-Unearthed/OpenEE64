"""The installer's words in each language it shows them in (tools/languages.py's): text(language, key, **values).
A key a language lacks is said in English. The log's lines (what the data tools print) stay in English.

The translations are first drafts: a native speaker's reading is welcome (a key's text here, nothing else changes).
"""

TEXTS = {
    "en": dict(
        window_title="OpenEE64 Setup",
        side_subtitle="Empire Earth, 64-bit",
        version="version {version}",
        language="Language",
        welcome_title="Welcome",
        welcome_body=(
            "OpenEE64 is Empire Earth rebuilt as a modern 64-bit game for Windows, macOS and Linux.\n\n"
            "It plays with your own copy of the game. Setup reads your Empire Earth and Art of Conquest "
            "folders (or their setup program), builds the game's data from them, and installs:\n\n"
            "   •  the game, with its intro movies\n"
            "   •  Art of Conquest as a mod (turn it on in the game's Mods page)\n"
            "   •  NeoEE, for online play\n\n"
            "Your original game folders and setup programs are only read, never changed."),
        next="Next", cancel="Cancel", back="Back", install="Install", close="Close", play="Play",
        browse="Browse…", its_folder="Its folder…", its_setup="Its setup program…",
        setup_programs="Setup programs", all_files="All files",
        games_title="Your games",
        classic_title="Empire Earth (Classic)",
        classic_hint="The folder with Empire Earth.exe and its Data folder, or its setup program.",
        aoc_title="Empire Earth: The Art of Conquest",
        aoc_hint="The folder with EE-AOC.exe, or its setup program. Leave empty to install without it.",
        dest_title="Install OpenEE64 in",
        dest_hint="Any folder you like; it is made when it does not exist.",
        shortcuts_windows="Add Start menu and desktop shortcuts",
        shortcuts_linux="Add to the applications menu",
        language_setup="The game is installed in {name}: the setup program has every language (the language "
                       "button below chooses).",
        language_folder="The game is installed in {name}, the language of your Empire Earth folder.",
        problem_classic="Choose the folder Empire Earth (Classic) is installed in (it has a Data folder and "
                        "Empire Earth.exe) or its setup program.",
        problem_aoc="The Art of Conquest must be a folder with a Data folder and EE-AOC.exe, or a setup program "
                    "that holds it.",
        problem_dest="Install OpenEE64 outside your original game folders: they are only read, never changed.",
        installing="Installing", starting="Starting…", step_of="Step {n} of {total}",
        files_done="{done} of {total} files", per_second="{rate}/s", files_per_second="{rate} files/s",
        frames_per_second="{rate} frames/s", seconds_left="about {n} s left", minutes_left="about {n} min left",
        movie_progress="Movie {movie} of {movies}  ·  frame {frames} of {total}",
        step_unpack="Unpacking the setup program", step_copy="Copying the game",
        step_build="Building the game data from Empire Earth", step_keep="Keeping the game data",
        step_mods="Adding the mods", step_aoc="Making Art of Conquest as a mod", step_movies="Converting the movies",
        step_finish="Finishing", step_done="Done in {seconds} s",
        ready_title="Ready to play",
        ready_body="OpenEE64 is installed in\n{dest}\n\nTo play the expansion, open Mods in the game's menu and turn on "
                   "Art of Conquest. To play online, turn on NeoEE.",
        failed="Setup could not finish",
    ),
    "de": dict(
        window_title="OpenEE64 Setup",
        side_subtitle="Empire Earth, 64 Bit",
        version="Version {version}",
        language="Sprache",
        welcome_title="Willkommen",
        welcome_body=(
            "OpenEE64 ist Empire Earth, neu gebaut als modernes 64-Bit-Spiel für Windows, macOS und Linux.\n\n"
            "Es wird mit deiner eigenen Kopie des Spiels gespielt. Das Setup liest deine Ordner von Empire Earth "
            "und Art of Conquest (oder deren Setup-Programm), erstellt daraus die Spieldaten und installiert:\n\n"
            "   •  das Spiel mit seinen Intro-Videos\n"
            "   •  Art of Conquest als Mod (im Mods-Menü des Spiels einschalten)\n"
            "   •  NeoEE für das Online-Spiel\n\n"
            "Deine ursprünglichen Spielordner und Setup-Programme werden nur gelesen, nie verändert."),
        next="Weiter", cancel="Abbrechen", back="Zurück", install="Installieren", close="Schließen",
        play="Spielen", browse="Durchsuchen…", its_folder="Den Ordner…", its_setup="Das Setup-Programm…",
        setup_programs="Setup-Programme", all_files="Alle Dateien",
        games_title="Deine Spiele",
        classic_title="Empire Earth (Classic)",
        classic_hint="Der Ordner mit Empire Earth.exe und dem Ordner Data, oder sein Setup-Programm.",
        aoc_title="Empire Earth: The Art of Conquest",
        aoc_hint="Der Ordner mit EE-AOC.exe, oder sein Setup-Programm. Leer lassen, um ohne es zu installieren.",
        dest_title="OpenEE64 installieren in",
        dest_hint="Ein beliebiger Ordner; er wird angelegt, wenn es ihn nicht gibt.",
        shortcuts_windows="Verknüpfungen im Startmenü und auf dem Desktop anlegen",
        shortcuts_linux="Zum Anwendungsmenü hinzufügen",
        language_setup="Das Spiel wird auf {name} installiert: Das Setup-Programm enthält alle Sprachen (die "
                       "Sprachschaltfläche unten wählt sie).",
        language_folder="Das Spiel wird auf {name} installiert, der Sprache deines Empire-Earth-Ordners.",
        problem_classic="Wähle den Ordner, in dem Empire Earth (Classic) installiert ist (mit dem Ordner Data und "
                        "Empire Earth.exe), oder sein Setup-Programm.",
        problem_aoc="Art of Conquest muss ein Ordner mit dem Ordner Data und EE-AOC.exe sein, oder ein "
                    "Setup-Programm, das es enthält.",
        problem_dest="Installiere OpenEE64 außerhalb deiner ursprünglichen Spielordner: Sie werden nur gelesen, "
                     "nie verändert.",
        installing="Installation", starting="Wird gestartet…", step_of="Schritt {n} von {total}",
        files_done="{done} von {total} Dateien", per_second="{rate}/s", files_per_second="{rate} Dateien/s",
        frames_per_second="{rate} Bilder/s", seconds_left="noch etwa {n} s", minutes_left="noch etwa {n} min",
        movie_progress="Video {movie} von {movies}  ·  Bild {frames} von {total}",
        step_unpack="Setup-Programm wird entpackt", step_copy="Spiel wird kopiert",
        step_build="Spieldaten werden aus Empire Earth erstellt", step_keep="Spieldaten werden beibehalten",
        step_mods="Mods werden hinzugefügt", step_aoc="Art of Conquest wird als Mod erstellt",
        step_movies="Videos werden umgewandelt", step_finish="Abschluss", step_done="Fertig in {seconds} s",
        ready_title="Bereit zum Spielen",
        ready_body="OpenEE64 ist installiert in\n{dest}\n\nFür die Erweiterung öffne im Spielmenü Mods und schalte "
                   "Art of Conquest ein. Für das Online-Spiel schalte NeoEE ein.",
        failed="Das Setup konnte nicht abgeschlossen werden",
    ),
    "es": dict(
        window_title="Instalación de OpenEE64",
        side_subtitle="Empire Earth, 64 bits",
        version="versión {version}",
        language="Idioma",
        welcome_title="Bienvenido",
        welcome_body=(
            "OpenEE64 es Empire Earth reconstruido como un juego moderno de 64 bits para Windows, macOS y Linux.\n\n"
            "Se juega con tu propia copia del juego. El instalador lee tus carpetas de Empire Earth y Art of "
            "Conquest (o su programa de instalación), crea con ellas los datos del juego e instala:\n\n"
            "   •  el juego, con sus vídeos de introducción\n"
            "   •  Art of Conquest como mod (actívalo en la página Mods del juego)\n"
            "   •  NeoEE, para jugar en línea\n\n"
            "Tus carpetas y programas de instalación originales solo se leen, nunca se modifican."),
        next="Siguiente", cancel="Cancelar", back="Atrás", install="Instalar", close="Cerrar", play="Jugar",
        browse="Examinar…", its_folder="Su carpeta…", its_setup="Su programa de instalación…",
        setup_programs="Programas de instalación", all_files="Todos los archivos",
        games_title="Tus juegos",
        classic_title="Empire Earth (Classic)",
        classic_hint="La carpeta con Empire Earth.exe y su carpeta Data, o su programa de instalación.",
        aoc_title="Empire Earth: The Art of Conquest",
        aoc_hint="La carpeta con EE-AOC.exe, o su programa de instalación. Déjalo vacío para instalar sin él.",
        dest_title="Instalar OpenEE64 en",
        dest_hint="La carpeta que quieras; se crea si no existe.",
        shortcuts_windows="Crear accesos directos en el menú Inicio y el escritorio",
        shortcuts_linux="Añadir al menú de aplicaciones",
        language_setup="El juego se instala en {name}: el programa de instalación tiene todos los idiomas (el botón "
                       "de idioma de abajo lo elige).",
        language_folder="El juego se instala en {name}, el idioma de tu carpeta de Empire Earth.",
        problem_classic="Elige la carpeta donde está instalado Empire Earth (Classic) (tiene una carpeta Data y "
                        "Empire Earth.exe) o su programa de instalación.",
        problem_aoc="Art of Conquest debe ser una carpeta con una carpeta Data y EE-AOC.exe, o un programa de "
                    "instalación que lo contenga.",
        problem_dest="Instala OpenEE64 fuera de tus carpetas originales del juego: solo se leen, nunca se "
                     "modifican.",
        installing="Instalando", starting="Iniciando…", step_of="Paso {n} de {total}",
        files_done="{done} de {total} archivos", per_second="{rate}/s", files_per_second="{rate} archivos/s",
        frames_per_second="{rate} fotogramas/s", seconds_left="quedan unos {n} s",
        minutes_left="quedan unos {n} min",
        movie_progress="Vídeo {movie} de {movies}  ·  fotograma {frames} de {total}",
        step_unpack="Descomprimiendo el programa de instalación", step_copy="Copiando el juego",
        step_build="Creando los datos del juego desde Empire Earth", step_keep="Conservando los datos del juego",
        step_mods="Añadiendo los mods", step_aoc="Creando Art of Conquest como mod",
        step_movies="Convirtiendo los vídeos", step_finish="Finalizando", step_done="Terminado en {seconds} s",
        ready_title="Listo para jugar",
        ready_body="OpenEE64 está instalado en\n{dest}\n\nPara jugar la expansión, abre Mods en el menú del juego y "
                   "activa Art of Conquest. Para jugar en línea, activa NeoEE.",
        failed="La instalación no pudo terminar",
    ),
    "fr": dict(
        window_title="Installation d'OpenEE64",
        side_subtitle="Empire Earth, 64 bits",
        version="version {version}",
        language="Langue",
        welcome_title="Bienvenue",
        welcome_body=(
            "OpenEE64 est Empire Earth reconstruit en jeu moderne 64 bits pour Windows, macOS et Linux.\n\n"
            "Il se joue avec votre propre exemplaire du jeu. L'installation lit vos dossiers Empire Earth et "
            "Art of Conquest (ou leur programme d'installation), en tire les données du jeu et installe :\n\n"
            "   •  le jeu, avec ses vidéos d'introduction\n"
            "   •  Art of Conquest en tant que mod (à activer dans la page Mods du jeu)\n"
            "   •  NeoEE, pour jouer en ligne\n\n"
            "Vos dossiers de jeu et programmes d'installation d'origine sont seulement lus, jamais modifiés."),
        next="Suivant", cancel="Annuler", back="Retour", install="Installer", close="Fermer", play="Jouer",
        browse="Parcourir…", its_folder="Son dossier…", its_setup="Son programme d'installation…",
        setup_programs="Programmes d'installation", all_files="Tous les fichiers",
        games_title="Vos jeux",
        classic_title="Empire Earth (Classic)",
        classic_hint="Le dossier contenant Empire Earth.exe et son dossier Data, ou son programme d'installation.",
        aoc_title="Empire Earth: The Art of Conquest",
        aoc_hint="Le dossier contenant EE-AOC.exe, ou son programme d'installation. Laissez vide pour installer "
                 "sans lui.",
        dest_title="Installer OpenEE64 dans",
        dest_hint="Le dossier de votre choix ; il est créé s'il n'existe pas.",
        shortcuts_windows="Ajouter des raccourcis au menu Démarrer et au Bureau",
        shortcuts_linux="Ajouter au menu des applications",
        language_setup="Le jeu est installé en {name} : le programme d'installation a toutes les langues (le "
                       "bouton de langue ci-dessous choisit).",
        language_folder="Le jeu est installé en {name}, la langue de votre dossier Empire Earth.",
        problem_classic="Choisissez le dossier où Empire Earth (Classic) est installé (il contient un dossier Data "
                        "et Empire Earth.exe) ou son programme d'installation.",
        problem_aoc="Art of Conquest doit être un dossier contenant un dossier Data et EE-AOC.exe, ou un programme "
                    "d'installation qui le contient.",
        problem_dest="Installez OpenEE64 hors de vos dossiers de jeu d'origine : ils sont seulement lus, jamais "
                     "modifiés.",
        installing="Installation", starting="Démarrage…", step_of="Étape {n} sur {total}",
        files_done="{done} fichiers sur {total}", per_second="{rate}/s", files_per_second="{rate} fichiers/s",
        frames_per_second="{rate} images/s", seconds_left="environ {n} s restantes",
        minutes_left="environ {n} min restantes",
        movie_progress="Vidéo {movie} sur {movies}  ·  image {frames} sur {total}",
        step_unpack="Décompression du programme d'installation", step_copy="Copie du jeu",
        step_build="Création des données du jeu à partir d'Empire Earth",
        step_keep="Conservation des données du jeu", step_mods="Ajout des mods",
        step_aoc="Création d'Art of Conquest en tant que mod", step_movies="Conversion des vidéos",
        step_finish="Finalisation", step_done="Terminé en {seconds} s",
        ready_title="Prêt à jouer",
        ready_body="OpenEE64 est installé dans\n{dest}\n\nPour jouer à l'extension, ouvrez Mods dans le menu du jeu et "
                   "activez Art of Conquest. Pour jouer en ligne, activez NeoEE.",
        failed="L'installation n'a pas pu se terminer",
    ),
    "it": dict(
        window_title="Installazione di OpenEE64",
        side_subtitle="Empire Earth, 64 bit",
        version="versione {version}",
        language="Lingua",
        welcome_title="Benvenuto",
        welcome_body=(
            "OpenEE64 è Empire Earth ricostruito come gioco moderno a 64 bit per Windows, macOS e Linux.\n\n"
            "Si gioca con la tua copia del gioco. L'installazione legge le cartelle di Empire Earth e Art of "
            "Conquest (o il loro programma di installazione), ne ricava i dati del gioco e installa:\n\n"
            "   •  il gioco, con i suoi filmati introduttivi\n"
            "   •  Art of Conquest come mod (da attivare nella pagina Mods del gioco)\n"
            "   •  NeoEE, per giocare online\n\n"
            "Le cartelle e i programmi di installazione originali vengono solo letti, mai modificati."),
        next="Avanti", cancel="Annulla", back="Indietro", install="Installa", close="Chiudi", play="Gioca",
        browse="Sfoglia…", its_folder="La sua cartella…", its_setup="Il suo programma di installazione…",
        setup_programs="Programmi di installazione", all_files="Tutti i file",
        games_title="I tuoi giochi",
        classic_title="Empire Earth (Classic)",
        classic_hint="La cartella con Empire Earth.exe e la cartella Data, o il suo programma di installazione.",
        aoc_title="Empire Earth: The Art of Conquest",
        aoc_hint="La cartella con EE-AOC.exe, o il suo programma di installazione. Lascia vuoto per installare "
                 "senza.",
        dest_title="Installa OpenEE64 in",
        dest_hint="Qualsiasi cartella; viene creata se non esiste.",
        shortcuts_windows="Aggiungi collegamenti al menu Start e al desktop",
        shortcuts_linux="Aggiungi al menu delle applicazioni",
        language_setup="Il gioco viene installato in {name}: il programma di installazione ha tutte le lingue (il "
                       "pulsante della lingua qui sotto sceglie).",
        language_folder="Il gioco viene installato in {name}, la lingua della tua cartella di Empire Earth.",
        problem_classic="Scegli la cartella in cui è installato Empire Earth (Classic) (contiene la cartella Data "
                        "ed Empire Earth.exe) o il suo programma di installazione.",
        problem_aoc="Art of Conquest deve essere una cartella con la cartella Data ed EE-AOC.exe, o un programma di "
                    "installazione che lo contiene.",
        problem_dest="Installa OpenEE64 fuori dalle cartelle originali del gioco: vengono solo lette, mai "
                     "modificate.",
        installing="Installazione", starting="Avvio…", step_of="Passo {n} di {total}",
        files_done="{done} di {total} file", per_second="{rate}/s", files_per_second="{rate} file/s",
        frames_per_second="{rate} fotogrammi/s", seconds_left="circa {n} s rimanenti",
        minutes_left="circa {n} min rimanenti",
        movie_progress="Filmato {movie} di {movies}  ·  fotogramma {frames} di {total}",
        step_unpack="Estrazione del programma di installazione", step_copy="Copia del gioco",
        step_build="Creazione dei dati del gioco da Empire Earth", step_keep="Conservazione dei dati del gioco",
        step_mods="Aggiunta delle mod", step_aoc="Creazione di Art of Conquest come mod",
        step_movies="Conversione dei filmati", step_finish="Completamento", step_done="Fatto in {seconds} s",
        ready_title="Pronto per giocare",
        ready_body="OpenEE64 è installato in\n{dest}\n\nPer giocare l'espansione, apri Mods nel menu del gioco e attiva "
                   "Art of Conquest. Per giocare online, attiva NeoEE.",
        failed="L'installazione non è stata completata",
    ),
    "pl": dict(
        window_title="Instalator OpenEE64",
        side_subtitle="Empire Earth, 64-bitowy",
        version="wersja {version}",
        language="Język",
        welcome_title="Witaj",
        welcome_body=(
            "OpenEE64 to Empire Earth odbudowane jako nowoczesna 64-bitowa gra dla systemów Windows, macOS i "
            "Linux.\n\n"
            "Gra korzysta z Twojej własnej kopii gry. Instalator odczytuje foldery Empire Earth i Art of Conquest "
            "(lub ich program instalacyjny), tworzy z nich dane gry i instaluje:\n\n"
            "   •  grę wraz z filmami wprowadzającymi\n"
            "   •  Art of Conquest jako mod (włącz go na stronie Mods w grze)\n"
            "   •  NeoEE do gry przez internet\n\n"
            "Oryginalne foldery gry i programy instalacyjne są tylko odczytywane, nigdy zmieniane."),
        next="Dalej", cancel="Anuluj", back="Wstecz", install="Zainstaluj", close="Zamknij", play="Graj",
        browse="Przeglądaj…", its_folder="Jej folder…", its_setup="Jej program instalacyjny…",
        setup_programs="Programy instalacyjne", all_files="Wszystkie pliki",
        games_title="Twoje gry",
        classic_title="Empire Earth (Classic)",
        classic_hint="Folder z plikiem Empire Earth.exe i folderem Data albo jej program instalacyjny.",
        aoc_title="Empire Earth: The Art of Conquest",
        aoc_hint="Folder z plikiem EE-AOC.exe albo jej program instalacyjny. Zostaw puste, aby zainstalować bez "
                 "niej.",
        dest_title="Zainstaluj OpenEE64 w",
        dest_hint="Dowolny folder; zostanie utworzony, jeśli nie istnieje.",
        shortcuts_windows="Dodaj skróty do menu Start i na pulpit",
        shortcuts_linux="Dodaj do menu aplikacji",
        language_setup="Gra zostanie zainstalowana w języku: {name}. Program instalacyjny zawiera wszystkie języki "
                       "(wybiera je przycisk języka poniżej).",
        language_folder="Gra zostanie zainstalowana w języku: {name}, języku Twojego folderu Empire Earth.",
        problem_classic="Wybierz folder, w którym zainstalowano Empire Earth (Classic) (zawiera folder Data i plik "
                        "Empire Earth.exe), albo jej program instalacyjny.",
        problem_aoc="Art of Conquest musi być folderem z folderem Data i plikiem EE-AOC.exe albo programem "
                    "instalacyjnym, który ją zawiera.",
        problem_dest="Zainstaluj OpenEE64 poza oryginalnymi folderami gry: są one tylko odczytywane, nigdy "
                     "zmieniane.",
        installing="Instalowanie", starting="Rozpoczynanie…", step_of="Krok {n} z {total}",
        files_done="{done} z {total} plików", per_second="{rate}/s", files_per_second="{rate} plików/s",
        frames_per_second="{rate} klatek/s", seconds_left="zostało ok. {n} s", minutes_left="zostało ok. {n} min",
        movie_progress="Film {movie} z {movies}  ·  klatka {frames} z {total}",
        step_unpack="Rozpakowywanie programu instalacyjnego", step_copy="Kopiowanie gry",
        step_build="Tworzenie danych gry z Empire Earth", step_keep="Zachowywanie danych gry",
        step_mods="Dodawanie modów", step_aoc="Tworzenie Art of Conquest jako modu",
        step_movies="Konwertowanie filmów", step_finish="Kończenie", step_done="Gotowe w {seconds} s",
        ready_title="Gotowe do gry",
        ready_body="OpenEE64 zainstalowano w\n{dest}\n\nAby zagrać w dodatek, otwórz Mods w menu gry i włącz Art of "
                   "Conquest. Aby grać przez internet, włącz NeoEE.",
        failed="Nie udało się ukończyć instalacji",
    ),
    "pt_BR": dict(
        window_title="Instalação do OpenEE64",
        side_subtitle="Empire Earth, 64 bits",
        version="versão {version}",
        language="Idioma",
        welcome_title="Bem-vindo",
        welcome_body=(
            "OpenEE64 é o Empire Earth reconstruído como um jogo moderno de 64 bits para Windows, macOS e Linux.\n\n"
            "Ele usa a sua própria cópia do jogo. A instalação lê as pastas do Empire Earth e do Art of Conquest "
            "(ou o programa de instalação delas), cria os dados do jogo a partir delas e instala:\n\n"
            "   •  o jogo, com seus vídeos de abertura\n"
            "   •  o Art of Conquest como mod (ative-o na página Mods do jogo)\n"
            "   •  o NeoEE, para jogar on-line\n\n"
            "As pastas e os programas de instalação originais são apenas lidos, nunca alterados."),
        next="Avançar", cancel="Cancelar", back="Voltar", install="Instalar", close="Fechar", play="Jogar",
        browse="Procurar…", its_folder="A pasta dele…", its_setup="O programa de instalação dele…",
        setup_programs="Programas de instalação", all_files="Todos os arquivos",
        games_title="Seus jogos",
        classic_title="Empire Earth (Classic)",
        classic_hint="A pasta com Empire Earth.exe e a pasta Data, ou o programa de instalação dele.",
        aoc_title="Empire Earth: The Art of Conquest",
        aoc_hint="A pasta com EE-AOC.exe, ou o programa de instalação dele. Deixe vazio para instalar sem ele.",
        dest_title="Instalar o OpenEE64 em",
        dest_hint="Qualquer pasta; ela é criada se não existir.",
        shortcuts_windows="Criar atalhos no menu Iniciar e na área de trabalho",
        shortcuts_linux="Adicionar ao menu de aplicativos",
        language_setup="O jogo será instalado em {name}: o programa de instalação tem todos os idiomas (o botão de "
                       "idioma abaixo escolhe).",
        language_folder="O jogo será instalado em {name}, o idioma da sua pasta do Empire Earth.",
        problem_classic="Escolha a pasta onde o Empire Earth (Classic) está instalado (ela tem uma pasta Data e o "
                        "Empire Earth.exe) ou o programa de instalação dele.",
        problem_aoc="O Art of Conquest deve ser uma pasta com uma pasta Data e o EE-AOC.exe, ou um programa de "
                    "instalação que o contenha.",
        problem_dest="Instale o OpenEE64 fora das pastas originais do jogo: elas são apenas lidas, nunca "
                     "alteradas.",
        installing="Instalando", starting="Iniciando…", step_of="Etapa {n} de {total}",
        files_done="{done} de {total} arquivos", per_second="{rate}/s", files_per_second="{rate} arquivos/s",
        frames_per_second="{rate} quadros/s", seconds_left="cerca de {n} s restantes",
        minutes_left="cerca de {n} min restantes",
        movie_progress="Vídeo {movie} de {movies}  ·  quadro {frames} de {total}",
        step_unpack="Descompactando o programa de instalação", step_copy="Copiando o jogo",
        step_build="Criando os dados do jogo a partir do Empire Earth", step_keep="Mantendo os dados do jogo",
        step_mods="Adicionando os mods", step_aoc="Criando o Art of Conquest como mod",
        step_movies="Convertendo os vídeos", step_finish="Concluindo", step_done="Concluído em {seconds} s",
        ready_title="Pronto para jogar",
        ready_body="O OpenEE64 está instalado em\n{dest}\n\nPara jogar a expansão, abra Mods no menu do jogo e ative o "
                   "Art of Conquest. Para jogar on-line, ative o NeoEE.",
        failed="A instalação não pôde ser concluída",
    ),
    "ru": dict(
        window_title="Установка OpenEE64",
        side_subtitle="Empire Earth, 64-битная",
        version="версия {version}",
        language="Язык",
        welcome_title="Добро пожаловать",
        welcome_body=(
            "OpenEE64 — это Empire Earth, заново собранная как современная 64-битная игра для Windows, macOS и "
            "Linux.\n\n"
            "Она работает с вашей собственной копией игры. Установщик читает папки Empire Earth и Art of Conquest "
            "(или их программу установки), создаёт из них данные игры и устанавливает:\n\n"
            "   •  игру со вступительными роликами\n"
            "   •  Art of Conquest как мод (включите его на странице Mods в игре)\n"
            "   •  NeoEE для игры по сети\n\n"
            "Исходные папки игры и программы установки только читаются и никогда не изменяются."),
        next="Далее", cancel="Отмена", back="Назад", install="Установить", close="Закрыть", play="Играть",
        browse="Обзор…", its_folder="Её папку…", its_setup="Её программу установки…",
        setup_programs="Программы установки", all_files="Все файлы",
        games_title="Ваши игры",
        classic_title="Empire Earth (Classic)",
        classic_hint="Папка с Empire Earth.exe и папкой Data или программа установки игры.",
        aoc_title="Empire Earth: The Art of Conquest",
        aoc_hint="Папка с EE-AOC.exe или её программа установки. Оставьте пустым, чтобы установить без неё.",
        dest_title="Установить OpenEE64 в",
        dest_hint="Любая папка; она будет создана, если её нет.",
        shortcuts_windows="Добавить ярлыки в меню «Пуск» и на рабочий стол",
        shortcuts_linux="Добавить в меню приложений",
        language_setup="Игра будет установлена на языке: {name}. В программе установки есть все языки (выберите "
                       "кнопкой языка внизу).",
        language_folder="Игра будет установлена на языке: {name} — на языке вашей папки Empire Earth.",
        problem_classic="Выберите папку, в которой установлена Empire Earth (Classic) (в ней есть папка Data и "
                        "Empire Earth.exe), или её программу установки.",
        problem_aoc="Art of Conquest — это папка с папкой Data и EE-AOC.exe или программа установки, которая её "
                    "содержит.",
        problem_dest="Установите OpenEE64 вне исходных папок игры: они только читаются и никогда не изменяются.",
        installing="Установка", starting="Запуск…", step_of="Шаг {n} из {total}",
        files_done="{done} из {total} файлов", per_second="{rate}/с", files_per_second="{rate} файлов/с",
        frames_per_second="{rate} кадров/с", seconds_left="осталось около {n} с",
        minutes_left="осталось около {n} мин",
        movie_progress="Ролик {movie} из {movies}  ·  кадр {frames} из {total}",
        step_unpack="Распаковка программы установки", step_copy="Копирование игры",
        step_build="Создание данных игры из Empire Earth", step_keep="Сохранение данных игры",
        step_mods="Добавление модов", step_aoc="Создание мода Art of Conquest",
        step_movies="Преобразование роликов", step_finish="Завершение", step_done="Готово за {seconds} с",
        ready_title="Всё готово к игре",
        ready_body="OpenEE64 установлена в\n{dest}\n\nЧтобы играть в дополнение, откройте Mods в меню игры и включите "
                   "Art of Conquest. Чтобы играть по сети, включите NeoEE.",
        failed="Не удалось завершить установку",
    ),
    "ko": dict(
        window_title="OpenEE64 설치",
        side_subtitle="Empire Earth, 64비트",
        version="버전 {version}",
        language="언어",
        welcome_title="환영합니다",
        welcome_body=(
            "OpenEE64는 Empire Earth를 Windows, macOS, Linux용 최신 64비트 게임으로 다시 만든 것입니다.\n\n"
            "가지고 계신 게임으로 플레이합니다. 설치 프로그램은 Empire Earth와 Art of Conquest 폴더(또는 그 설치 "
            "프로그램)를 읽어 게임 데이터를 만들고 다음을 설치합니다.\n\n"
            "   •  게임과 오프닝 동영상\n"
            "   •  모드로 된 Art of Conquest (게임의 Mods 페이지에서 켜십시오)\n"
            "   •  온라인 플레이용 NeoEE\n\n"
            "원래 게임 폴더와 설치 프로그램은 읽기만 하며 절대 바꾸지 않습니다."),
        next="다음", cancel="취소", back="뒤로", install="설치", close="닫기", play="플레이",
        browse="찾아보기…", its_folder="폴더…", its_setup="설치 프로그램…",
        setup_programs="설치 프로그램", all_files="모든 파일",
        games_title="게임 선택",
        classic_title="Empire Earth (Classic)",
        classic_hint="Empire Earth.exe와 Data 폴더가 있는 폴더 또는 그 설치 프로그램입니다.",
        aoc_title="Empire Earth: The Art of Conquest",
        aoc_hint="EE-AOC.exe가 있는 폴더 또는 그 설치 프로그램입니다. 비워 두면 없이 설치합니다.",
        dest_title="OpenEE64 설치 위치",
        dest_hint="원하는 폴더를 고르십시오. 없으면 새로 만듭니다.",
        shortcuts_windows="시작 메뉴와 바탕 화면에 바로 가기 만들기",
        shortcuts_linux="응용 프로그램 메뉴에 추가",
        language_setup="게임을 {name}(으)로 설치합니다. 설치 프로그램에는 모든 언어가 들어 있습니다(아래의 언어 단추로 "
                       "고르십시오).",
        language_folder="게임을 Empire Earth 폴더의 언어인 {name}(으)로 설치합니다.",
        problem_classic="Empire Earth (Classic)이 설치된 폴더(Data 폴더와 Empire Earth.exe가 있음) 또는 그 설치 "
                        "프로그램을 고르십시오.",
        problem_aoc="Art of Conquest는 Data 폴더와 EE-AOC.exe가 있는 폴더이거나, 이를 담은 설치 프로그램이어야 "
                    "합니다.",
        problem_dest="원래 게임 폴더 밖에 OpenEE64를 설치하십시오. 원래 폴더는 읽기만 하며 바꾸지 않습니다.",
        installing="설치 중", starting="시작하는 중…", step_of="{total}단계 중 {n}단계",
        files_done="파일 {total}개 중 {done}개", per_second="{rate}/초", files_per_second="초당 파일 {rate}개",
        frames_per_second="초당 {rate}프레임", seconds_left="약 {n}초 남음", minutes_left="약 {n}분 남음",
        movie_progress="동영상 {movies}개 중 {movie}번째  ·  프레임 {total}개 중 {frames}",
        step_unpack="설치 프로그램 압축 푸는 중", step_copy="게임 복사 중",
        step_build="Empire Earth에서 게임 데이터 만드는 중", step_keep="게임 데이터 유지 중",
        step_mods="모드 추가 중", step_aoc="Art of Conquest를 모드로 만드는 중", step_movies="동영상 변환 중",
        step_finish="마무리 중", step_done="{seconds}초 만에 완료",
        ready_title="플레이 준비 완료",
        ready_body="OpenEE64가 다음 위치에 설치되었습니다.\n{dest}\n\n확장팩을 플레이하려면 게임 메뉴에서 Mods를 열고 "
                   "Art of Conquest를 켜십시오. 온라인으로 플레이하려면 NeoEE를 켜십시오.",
        failed="설치를 마치지 못했습니다",
    ),
    "zh_CN": dict(
        window_title="OpenEE64 安装程序",
        side_subtitle="Empire Earth，64 位",
        version="版本 {version}",
        language="语言",
        welcome_title="欢迎",
        welcome_body=(
            "OpenEE64 是重建为适用于 Windows、macOS 和 Linux 的现代 64 位游戏的 Empire Earth。\n\n"
            "它使用您自己的游戏副本。安装程序会读取您的 Empire Earth 和 Art of Conquest 文件夹（或它们的安装程序），"
            "据此生成游戏数据，并安装：\n\n"
            "   •  游戏及其片头动画\n"
            "   •  作为模组的 Art of Conquest（在游戏的 Mods 页面中开启）\n"
            "   •  用于联机游戏的 NeoEE\n\n"
            "您原来的游戏文件夹和安装程序只会被读取，绝不会被更改。"),
        next="下一步", cancel="取消", back="上一步", install="安装", close="关闭", play="开始游戏",
        browse="浏览…", its_folder="它的文件夹…", its_setup="它的安装程序…",
        setup_programs="安装程序", all_files="所有文件",
        games_title="您的游戏",
        classic_title="Empire Earth (Classic)",
        classic_hint="包含 Empire Earth.exe 和 Data 文件夹的文件夹，或它的安装程序。",
        aoc_title="Empire Earth: The Art of Conquest",
        aoc_hint="包含 EE-AOC.exe 的文件夹，或它的安装程序。留空则不安装它。",
        dest_title="将 OpenEE64 安装到",
        dest_hint="任意文件夹；不存在时会自动创建。",
        shortcuts_windows="在开始菜单和桌面创建快捷方式",
        shortcuts_linux="添加到应用程序菜单",
        language_setup="游戏将以{name}安装：安装程序包含所有语言（用下方的语言按钮选择）。",
        language_folder="游戏将以{name}安装，即您的 Empire Earth 文件夹的语言。",
        problem_classic="请选择 Empire Earth (Classic) 的安装文件夹（其中有 Data 文件夹和 Empire Earth.exe）或它的安装程序。",
        problem_aoc="Art of Conquest 必须是包含 Data 文件夹和 EE-AOC.exe 的文件夹，或包含它的安装程序。",
        problem_dest="请将 OpenEE64 安装在原游戏文件夹之外：原文件夹只会被读取，绝不会被更改。",
        installing="正在安装", starting="正在开始…", step_of="第 {n} 步，共 {total} 步",
        files_done="{done} / {total} 个文件", per_second="{rate}/秒", files_per_second="每秒 {rate} 个文件",
        frames_per_second="每秒 {rate} 帧", seconds_left="约剩 {n} 秒", minutes_left="约剩 {n} 分钟",
        movie_progress="动画 {movie} / {movies}  ·  帧 {frames} / {total}",
        step_unpack="正在解压安装程序", step_copy="正在复制游戏", step_build="正在从 Empire Earth 生成游戏数据",
        step_keep="保留游戏数据", step_mods="正在添加模组", step_aoc="正在将 Art of Conquest 制作为模组",
        step_movies="正在转换动画", step_finish="正在完成", step_done="用时 {seconds} 秒完成",
        ready_title="可以开始游戏了",
        ready_body="OpenEE64 已安装到\n{dest}\n\n要玩资料片，请在游戏菜单中打开 Mods 并开启 Art of Conquest。"
                   "要联机游戏，请开启 NeoEE。",
        failed="安装未能完成",
    ),
    "zh_TW": dict(
        window_title="OpenEE64 安裝程式",
        side_subtitle="Empire Earth，64 位元",
        version="版本 {version}",
        language="語言",
        welcome_title="歡迎",
        welcome_body=(
            "OpenEE64 是重新打造為適用於 Windows、macOS 與 Linux 的現代 64 位元遊戲的 Empire Earth。\n\n"
            "它使用您自己的遊戲。安裝程式會讀取您的 Empire Earth 與 Art of Conquest 資料夾（或它們的安裝程式），"
            "據此產生遊戲資料，並安裝：\n\n"
            "   •  遊戲及其片頭動畫\n"
            "   •  作為模組的 Art of Conquest（在遊戲的 Mods 頁面中開啟）\n"
            "   •  用於線上遊戲的 NeoEE\n\n"
            "您原本的遊戲資料夾與安裝程式只會被讀取，絕不會被變更。"),
        next="下一步", cancel="取消", back="上一步", install="安裝", close="關閉", play="開始遊戲",
        browse="瀏覽…", its_folder="它的資料夾…", its_setup="它的安裝程式…",
        setup_programs="安裝程式", all_files="所有檔案",
        games_title="您的遊戲",
        classic_title="Empire Earth (Classic)",
        classic_hint="包含 Empire Earth.exe 與 Data 資料夾的資料夾，或它的安裝程式。",
        aoc_title="Empire Earth: The Art of Conquest",
        aoc_hint="包含 EE-AOC.exe 的資料夾，或它的安裝程式。留空則不安裝它。",
        dest_title="將 OpenEE64 安裝到",
        dest_hint="任何資料夾；不存在時會自動建立。",
        shortcuts_windows="在開始功能表與桌面建立捷徑",
        shortcuts_linux="加入應用程式選單",
        language_setup="遊戲將以{name}安裝：安裝程式包含所有語言（以下方的語言按鈕選擇）。",
        language_folder="遊戲將以{name}安裝，即您的 Empire Earth 資料夾的語言。",
        problem_classic="請選擇 Empire Earth (Classic) 的安裝資料夾（其中有 Data 資料夾與 Empire Earth.exe）或它的安裝程式。",
        problem_aoc="Art of Conquest 必須是包含 Data 資料夾與 EE-AOC.exe 的資料夾，或包含它的安裝程式。",
        problem_dest="請將 OpenEE64 安裝在原本的遊戲資料夾之外：原資料夾只會被讀取，絕不會被變更。",
        installing="正在安裝", starting="正在開始…", step_of="第 {n} 步，共 {total} 步",
        files_done="{done} / {total} 個檔案", per_second="{rate}/秒", files_per_second="每秒 {rate} 個檔案",
        frames_per_second="每秒 {rate} 格", seconds_left="約剩 {n} 秒", minutes_left="約剩 {n} 分鐘",
        movie_progress="動畫 {movie} / {movies}  ·  畫格 {frames} / {total}",
        step_unpack="正在解壓縮安裝程式", step_copy="正在複製遊戲", step_build="正在從 Empire Earth 產生遊戲資料",
        step_keep="保留遊戲資料", step_mods="正在加入模組", step_aoc="正在將 Art of Conquest 製作為模組",
        step_movies="正在轉換動畫", step_finish="正在完成", step_done="花費 {seconds} 秒完成",
        ready_title="可以開始遊戲了",
        ready_body="OpenEE64 已安裝到\n{dest}\n\n要玩資料片，請在遊戲選單中開啟 Mods 並開啟 Art of Conquest。"
                   "要線上遊戲，請開啟 NeoEE。",
        failed="安裝未能完成",
    ),
}


def text(language, key, **values):
    """the words of key in the language (a tag of tools/languages.py), else in English, with values filled in"""
    words = TEXTS.get(language, {}).get(key) or TEXTS["en"][key]
    return words.format(**values) if values else words


if __name__ == "__main__":   # (every language has every key, and its values' fields are English's)
    import re
    import sys
    bad = []
    for tag, words in TEXTS.items():
        for key, english in TEXTS["en"].items():
            if key not in words:
                bad.append(f"{tag}: no {key}")
            elif set(re.findall(r"{(\w+)}", words[key])) != set(re.findall(r"{(\w+)}", english)):
                bad.append(f"{tag}: {key}'s fields differ from English's")
        bad += [f"{tag}: {key} is no key of English's" for key in words if key not in TEXTS["en"]]
    print("\n".join(bad) or f"{len(TEXTS)} languages, {len(TEXTS['en'])} keys each: complete")
    sys.exit(1 if bad else 0)
