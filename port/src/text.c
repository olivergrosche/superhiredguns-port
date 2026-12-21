/* The texts of the port itself in two languages. They are written in German where they are used; tr() gives the English ones when the game speaks English (g_lang 0).
 * Whatever the original says comes from its own files in either language. Words the original has too are taken from its Phrasebook.eng.
 * Forms with %s or %d must keep the order of their places. tests/texte.py finds texts without a partner, forms that do not match and lines that are too long. */
#include "hg.h"
#include <stdio.h>
#include <string.h>

static const struct { const char *de, *en; } TEXT[] = {
    /* ---- menus */
    { "Weiterspielen", "Continue" }, { "Neues Spiel starten", "Start a new game" }, { "Spiel laden", "Load game" }, { "Spiel speichern", "Save game" }, { "Testgelände", "Test ground" }, { "Optionen", "Options" }, { "Beenden", "Quit" },
    { "Ein Spieler", "Single player" }, { "Zwei Spieler", "Two players" }, { "Drei Spieler", "Three players" }, { "Vier Spieler", "Four players" },
    { "Vollständige Operation", "Full campaign" }, { "Kurz-Action-Spiel", "Short action game" }, { "Training", "Training" },
    { "Steuerung", "Controls" }, { "Nochmals versuchen", "Retry this level" }, { "Einsatz abbrechen", "Abort mission" }, { "Hauptmenü", "Main menu" }, { "Wer spielt wen?", "Who plays whom?" },
    { "Ein DMA-Design-Spiel von Scott Johnston, 1993 Psygnosis", "A DMA Design game by Scott Johnston, 1993 Psygnosis" },
    { "Spielart auswählen", "Select game type" }, { "Wieviel Mitspieler?", "How many players?" }, { "Wer spielt mit?", "Who is playing?" },
    { "Kurz-Action 1", "Action pack one" }, { "Kurz-Action 2", "Action pack two" }, { "Kurz-Action 3", "Action pack three" }, { "Kurz-Action 4", "Action pack four" },
    { "Tiergehege", "Animal Enclosure" }, { "Reaktor", "Reactor" }, { "Zuchthaus", "Penitentiary" }, { "Überleben", "Staying Alive" }, { "Garten von Jarrys", "Garden of Jarrys" }, { "Lemming-Kriege 1", "Lemming Wars 1" },
    { "Stromgenerator", "Power Generator" }, { "Die Anstalt", "The Asylum" }, { "Großer Käse", "Big Cheese" }, { "Flucht in den Tod", "Escape To Death" }, { "Bat-Mobil", "Bat Mobile" }, { "Buckminster-Park", "Buckminster Park" },
    { "Freizeitzentrum", "Leisure Centre" }, { "Leichenhalle", "Skeletal Hall" }, { "Städtische Siedlung", "Urban Development" }, { "Einkaufspassage", "Shopping Mall" }, { "Lemming-Kriege 2", "Lemming Wars 2" },
    { "Erkundung", "Exploration" }, { "Hindernisse", "Obstacles" }, { "Feuerkampf", "Fire Fight" }, { "Wurfreichweite", "Throwing Range" }, { "Wachdienst", "Sentry Duty" },
    { "Tippen", "Tap" }, { "Zurück-Geste", "Back gesture" }, { "Leertaste", "Space" }, { "Rücktaste", "Backspace" }, { "Pfeile", "arrows" }, { "Stick", "stick" }, { "Enter", "Enter" }, { "Esc", "Esc" },
    { "%s: auswählen", "%s: select" }, { "%s: auswählen     %s: zurück", "%s: select     %s: back" }, { "%s: weiter", "%s: continue" },
    { "%s: auswählen     zur Seite wischen: nächste Liste     %s: zurück", "%s: select     swipe sideways: next list     %s: back" },
    { "%s: auswählen     links, rechts: nächste Liste     %s: zurück", "%s: select     left, right: next list     %s: back" },
    { "%s: weiter mit %s%s%s", "%s: continue %s%s%s" }, { "der Operation", "the campaign" }, { "der Kurz-Action", "the short action game" }, { "dem Training", "the training" },
    { "links, rechts: Figur     %s: nehmen, freigeben     %s: Netzwerk     %s: fertig", "left, right: character     %s: take, release     %s: network     %s: done" }, { "links, rechts: Figur     %s: nehmen, freigeben", "left, right: character     %s: take, release" },
    { "Spieler %d wählt Figur %d     %s: nehmen     %s: letzte Wahl löschen", "Player %d picks character %d     %s: take     %s: erase last choice" },
    { "Helles Bild antippen: ins Team     andere: blättern     Team antippen: letzte Wahl löschen", "Tap the bright picture: join the team     others: browse     tap the team: erase last choice" },
    { "%s: ins Team     links, rechts: blättern     %s: letzte Wahl löschen     %s: Stammteam", "%s: join the team     left, right: browse     %s: erase last choice     %s: standard team" },
    { "Dein Team ist komplett - %s: weiter     %s: letzte Wahl löschen", "Your team is complete - %s: continue     %s: erase last choice" },
    { "*** SYSTEMMELDUNG ***", "*** SYSTEM MESSAGE ***" }, { "Hier warst du schon, willst du weiter forschen?", "You have been here already, explore again?" },
    { "Ja, die Gegend erforschen.", "Yes, explore the location." }, { "Nein, nur hinbewegen.", "No, just move there." },
    { "Antippen: wählen, nochmals: hingehen   %s: Menü", "Tap: choose, tap again: go there   %s: menu" }, { "%s: hingehen   %s: Ort wählen   %s: speichern, Menü", "%s: go there   %s: choose a place   %s: save, menu" },
    { "%s: Einsatz beginnen     %s: wer spielt wen     %s: zurück", "%s: start the mission     %s: who plays whom     %s: back" }, { "%s: Einsatz beginnen     %s: zurück", "%s: start the mission     %s: back" },
    { "*** PAUSE ***", "*** GAME PAUSED ***" }, { "Missionszeit abgelaufen.", "Mission time expired." },
    { "Tasten mit dem Finger an ihren Platz ziehen.", "Drag the buttons to where you want them." }, { "Aufeinander geht nicht, dann springt sie zurück.", "Not on top of each other, or they jump back." },
    { "Antippen: ändern     %s: zurück", "Tap: change     %s: back" }, { "links, rechts: ändern     %s: zurück", "left, right: change     %s: back" },
    { "RAUM KOMPROMITTIERT", "AREA COMPROMISED" }, { "RAUM NICHT KOMPROMITTIERT", "AREA HAS NOT BEEN COMPROMISED" }, { " - AUSSER REICHWEITE", " - OUT OF REACH" },
    { "Kraft", "Physique" }, { "Geschick", "Agility" },
    /* ---- playing over the network */
    { "Im Netzwerk mitspielen", "Join a network game" }, { "Das andere Gerät wählt mehrere Mitspieler und öffnet dort das Netzwerk.", "The other machine chooses several players and opens the network there." },
    { "Auch Spieler von anderen Geräten hereinlassen", "Let players from other machines in, too" }, { "Im Netzwerk offen unter %s, verbunden: %d", "Open in the network at %s, connected: %d" }, { "Dort: Neues Spiel starten, Im Netzwerk mitspielen.", "There: Start a new game, Join a network game." },
    { "Weitere Spieler: mit einem Controller oder übers Netzwerk.", "Further players: with a controller or over the network." }, { "kommt noch", "awaited" }, { "das bist du", "that's you" }, { "Auch übers Internet, mit einem Code", "Over the internet too, with a code" }, { "Internet-Code: %.3s %.3s", "Internet code: %.3s %.3s" }, { "Hole einen Code ...", "Getting a code ..." }, { "Suche das Spiel ...", "Looking for the game ..." },
    { "Dort: Neues Spiel starten, Im Netzwerk mitspielen, Internet-Code.", "There: Start a new game, Join a network game, Internet code." }, { "Mit einem Internet-Code beitreten", "Join with an internet code" }, { "Internet-Code eingeben", "Enter the internet code" },
    { "Spieler 1 sieht ihn auf der Seite \"Wer spielt mit?\".", "Player 1 sees it on the page \"Who is playing?\"." }, { "löschen", "erase" }, { "%s: abbrechen", "%s: cancel" }, { "Kein Internet", "No internet" }, { "Der Vermittler im Internet antwortet nicht", "The server that brings players together does not answer" },
    { "Der Vermittler im Internet antwortet falsch", "The server that brings players together gives a wrong answer" }, { "Diesen Code gibt es nicht oder nicht mehr", "There is no such code, or no longer" }, { "Zu viele Versuche, bitte eine Minute warten", "Too many tries, please wait a minute" }, { "Das Spiel ist voll", "The game is full" },
    { "Keine direkte Verbindung möglich, oft so bei Mobilfunk und in Firmen", "No direct connection possible, often so in mobile and company networks" },
    { "macOS lässt das Spiel nicht ins Netzwerk: Systemeinstellungen,", "macOS keeps the game out of the network: System Settings," },
    { "Datenschutz & Sicherheit, Lokales Netzwerk, SuperHiredGuns einschalten.", "Privacy & Security, Local Network, switch SuperHiredGuns on." }, { "macOS sperrt das Netzwerk: Datenschutz & Sicherheit, Lokales Netzwerk.", "macOS blocks the network: Privacy & Security, Local Network." },
    { "PIXELGRÖSSE %.0s%d: LÄUFT SO FLÜSSIGER", "PIXEL SIZE %.0s%d: RUNS SMOOTHER THIS WAY" }, { "Ein Spieler mehr: Die Wahl geht neu los", "One more player: choosing starts again" }, { "Die Anmeldung ist vorbei. Im Einsatz bekommst du eine freie Figur.", "Signing on is over. You get a free character in the mission." }, { "Antippen", "Tap" }, { "Controller: A drücken     %s: Netzwerk     %s: zurück", "Controller: press A     %s: network     %s: back" },
    { "Spieler %d wählt gerade Figur %d", "Player %d is picking character %d" }, { "Spieler %d wählt gerade Figur %d, danach bist du dran", "Player %d is picking character %d, then it's your turn" },
    { "Du bist dran, Figur %d     %s: nehmen     %s: letzte Wahl löschen", "Your turn, character %d     %s: take     %s: erase last choice" }, { "helles Bild antippen", "tap the bright picture" }, { "Team antippen", "tap the team" }, { "Das Team ist komplett, Spieler 1 macht weiter.", "The team is complete, player 1 goes on." }, { "Spieler 1 sucht den nächsten Ort aus.", "Player 1 chooses the next place." }, { "Spieler 1 macht weiter.", "Player 1 goes on." },
    { "Beitreten: %s  (%s)", "Join: %s  (%s)" }, { "Beitreten über Adresse: %s%s", "Join by address: %s%s" },
    { "Im Heimnetz ist noch kein offenes Spiel zu sehen.", "No open game to be seen in the local network yet." },
    { "Adresse mit der Tastatur eingeben", "Type the address on the keyboard" }, { "Verbunden", "Connected" }, { "Es geht los, sobald Spieler 1 so weit ist.", "It starts as soon as player 1 is ready." }, { "%s: Verbindung trennen", "%s: disconnect" },
    { "Netzwerk nicht verfügbar", "Network not available" }, { "Auf diesem Gerät ist schon ein Spiel offen", "A game is already open on this machine" }, { "Keine Adresse", "No address" }, { "Adresse nicht gefunden", "Address not found" },
    { "Keine Verbindung", "No connection" }, { "Verbinde ...", "Connecting ..." }, { "Dort läuft eine andere Fassung des Spiels", "Another version of the game is running there" }, { "Verbindung verloren", "Connection lost" },
    { "EIN MITSPIELER AUS DEM NETZ IST DA", "A PLAYER FROM THE NETWORK IS HERE" }, { "DER GASTGEBER MACHT PAUSE", "THE HOST HAS PAUSED THE GAME" },
    /* ---- who plays whom, results */
    { "gefallen", "killed" }, { "Spieler %d", "Player %d" }, { "Begleiter", "Companion" }, { "ist dabei", "is in" }, { "A drücken", "press A" }, { "wartet", "waiting" },
    { "Einsatz beendet", "Mission completed" }, { "Missionsziel erfüllt", "Objective completed" }, { "entkommen", "escaped" }, { "im Einsatz", "still inside" }, { "Leben %d", "Health %d" }, { "Abschüsse %d", "Kills %d" }, { "Erfahrung %d", "Exp. %d" },
    { "T.B.S. gratuliert %s und bedauert die weniger erfolgreichen ...", "T.B.S. congratulates %s, with condolences to the lesser participants ..." },
    /* ---- saved games */
    { "Test", "Test" }, { "Operation", "Campaign" }, { "Kurz-Action", "Short action" }, { "Zum Hauptmenü", "To the main menu" }, { "Lieber laden", "Load instead" }, { "Lieber speichern", "Save instead" },
    { "Platz %d", "Slot %d" }, { "Automatisch%.0d", "Automatic%.0d" }, { "leer", "empty" }, { ", im Einsatz", ", in a mission" }, { "Einsätze: %d", "Missions: %d" },
    { "Dieser Stand ist beschädigt", "This saved game is damaged" }, { "Wer gefallen ist, spielt nicht mehr mit", "The dead do not play any more" }, { "Die Figur gehört Spieler %d", "This character belongs to player %d" },
    { "Spieler %d hat noch keine Figur", "Player %d has no character yet" }, { "Die Figur gehört Spieler %d, noch einmal: weg damit", "Player %d has this character. Once more: take it away" }, { "Schon im Team", "Already in the team" }, { "Die Landezone ist leer", "The dropzone is empty" }, { "Zu weit weg - nur über Nachbarorte", "Too far away - go place by place" },
    { "Jetzt wird gespeichert", "Now saving" }, { "Jetzt wird geladen", "Now loading" }, { "Dieser Platz speichert von selbst", "This slot saves by itself" }, { "Gespeichert", "Saved" }, { "Speichern ist fehlgeschlagen", "Saving failed" },
    { "Dieser Platz ist leer", "This slot is empty" }, { "Dieser Controller wird nicht erkannt", "This controller is not recognised" }, { "Controller getrennt", "Controller disconnected" },
    /* ---- options */
    { "Ansicht", "View" }, { "Pixelgröße", "Pixel size" }, { "Fadenkreuz", "Crosshair" }, { "Fadenkreuzfarbe", "Crosshair colour" }, { "Effekte", "Effects" }, { "Sprache", "Language" }, { "Lautstärke Effekte", "Volume of effects" },
    { "Lautstärke Musik", "Volume of music" }, { "Klangbild", "Sound" }, { "Stereo", "Stereo" }, { "Monster", "Monsters" }, { "Eigenbeschuss", "Friendly fire" }, { "Automatisch nachladen", "Automatic reloading" }, { "Schaden bei Stürzen", "Damage from falls" }, { "Wasserschaden an der Ausrüstung", "Water damage to equipment" }, { "Halb so viel", "Half as much" }, { "Keiner", "None" },
    { "Tasten für die Finger", "Touch buttons" }, { "Zurück", "Back" }, { "Vier gleich große", "Four of the same size" }, { "Eine groß, drei klein", "One large, three small" }, { "Vollbild, drei klein", "Full screen, three small" }, { "Vollbild, nur eine", "Full screen, only one" },
    { "Punkt", "Dot" }, { "Kleines Kreuz", "Small cross" }, { "Größeres Kreuz", "Larger cross" }, { "Weiß", "White" }, { "Grün", "Green" }, { "Rot", "Red" }, { "aus", "off" }, { "an", "on" },
    { "Amiga 500, warm", "Amiga 500, warm" }, { "Amiga 1200, hell", "Amiga 1200, bright" }, { "Wie am Amiga", "As on the Amiga" }, { "Weich, für Kopfhörer", "Soft, for headphones" },
    { "Wie im Original", "As in the original" }, { "Leicht, ein Viertel Schaden", "Easy, a quarter of the damage" }, { "Friedlich", "Peaceful" }, { "an, wie im Original", "on, as in the original" }, { "aus, wie im Original", "off, as in the original" },
    { "anordnen ...", "arrange ..." },
    /* ---- messages in a mission */
    { "ALLE VIER FIGUREN SIND BESETZT", "ALL FOUR CHARACTERS ARE TAKEN" }, { "SPIELER 2: %s", "PLAYER 2: %s" }, { "SPIELER 3: %s", "PLAYER 3: %s" }, { "SPIELER 4: %s", "PLAYER 4: %s" },
    { "CONTROLLER 1 GETRENNT", "CONTROLLER 1 DISCONNECTED" }, { "CONTROLLER 1 GETRENNT - TASTATUR GEHT WEITER", "CONTROLLER 1 DISCONNECTED - KEYBOARD STILL WORKS" }, { "%s GEHÖRT WIEDER ZUM TEAM", "%s IS BACK IN THE TEAM" },
    { "DIESER CONTROLLER WIRD NICHT ERKANNT", "THIS CONTROLLER IS NOT RECOGNISED" }, { "WIE IM ORIGINAL", "AS IN THE ORIGINAL" }, { "LEICHT, EIN VIERTEL SCHADEN", "EASY, A QUARTER OF THE DAMAGE" }, { "FRIEDLICH", "PEACEFUL" }, { "MONSTER: %s", "MONSTERS: %s" },
    { "DIE ANDEREN KOMMEN NACH", "THE OTHERS ARE FOLLOWING" }, { "ZEIT %d:%02d", "TIME %d:%02d" }, { "DAS GIFT LÄSST NACH", "THE POISON WEARS OFF" }, { "KEIN SCHADEN ZU REPARIEREN", "NO DAMAGE TO REPAIR" }, { "SCHON GANZ GESUND", "ALREADY IN FULL HEALTH" },
    { "MUSIK: %s", "MUSIC: %s" }, { "KLANGBILD: %s", "SOUND: %s" }, { "AMIGA 1200, HELL", "AMIGA 1200, BRIGHT" }, { "AMIGA 500, WARM", "AMIGA 500, WARM" }, { "STEREO: %s", "STEREO: %s" }, { "WEICH, FÜR KOPFHÖRER", "SOFT, FOR HEADPHONES" },
    { "WIE AM AMIGA", "AS ON THE AMIGA" }, { "EFFEKTE", "EFFECTS" }, { "MUSIK", "MUSIC" }, { "LAUTSTÄRKE", "VOLUME" },
    { "TITELBILD", "TITLE" }, { "SÖLDNER WÄHLEN", "CHOOSING THE TEAM" }, { "WELTKARTE", "WORLD MAP" }, { "EINSATZBERICHT 1", "BRIEFING 1" }, { "EINSATZBERICHT 2", "BRIEFING 2" }, { "EINSATZBERICHT 3", "BRIEFING 3" }, { "EINSATZBERICHT 4", "BRIEFING 4" }, { "EINSATZBERICHT 5", "BRIEFING 5" }, { "VORSPANN", "INTRO" }, { "ABSPANN", "OUTRO" }, { "ENDE DES TRUPPS", "DEATH" },
    { "VIER ANSICHTEN", "FOUR VIEWS" }, { "EINE GROSS, DREI KLEIN", "ONE LARGE, THREE SMALL" }, { "VOLLBILD", "FULL SCREEN" }, { "VOLLBILD, NUR EINE", "FULL SCREEN, ONLY ONE" }, { "AN", "ON" }, { "AUS", "OFF" },
    { "KARTE %02d   %s   EFFEKTE %s   PIXEL %d   %.0f BILDER/S   %s HILFE", "MAP %02d   %s   EFFECTS %s   PIXEL %d   %.0f FRAMES/S   %s HELP" },
    { "AKTION:  AUFNEHMEN", "ACTION:  PICK UP" }, { "A  AUFNEHMEN", "A  PICK UP" }, { "E  AUFNEHMEN", "E  PICK UP" }, { "A  SCHIEBEN   X  ZIEHEN", "A  PUSH   X  PULL" }, { "E  SCHIEBEN   R  ZIEHEN", "E  PUSH   R  PULL" },
    { "LEERTASTE  BENUTZEN", "SPACE  USE" }, { "RT  BENUTZEN", "RT  USE" }, { "LEER", "EMPTY" }, { "DRAUSSEN", "OUTSIDE" }, { "GEFALLEN", "KILLED" },
    { "EIN FINGER: SCHIEBEN   ZWEI FINGER: ZOOM", "ONE FINGER: MOVE   TWO FINGERS: ZOOM" }, { "LINKER STICK: SCHIEBEN   LT, RT: ZOOM   KREUZ: EBENE   A: ZUR FIGUR", "LEFT STICK: MOVE   LT, RT: ZOOM   D-PAD: LEVEL   A: BACK TO ME" },
    { "MAUS ZIEHEN: SCHIEBEN   RAD: ZOOM   PFEILE: EBENE   RECHTE TASTE: ZUR FIGUR", "DRAG: MOVE   WHEEL: ZOOM   ARROWS: LEVEL   RIGHT BUTTON: BACK TO ME" }, { "KEINE DTS-EINHEIT IM GEPÄCK", "NO DTS UNIT IN THE BAG" },
    { "EBENE %d   %s%d", "LEVEL %d   %s%d" }, { "EBENE %d", "LEVEL %d" },
    /* ---- orders */
    { "TEAM", "TEAM" }, { "DAS DA ANGREIFEN", "ATTACK THAT" }, { "DAS DA HOLEN", "FETCH THAT" }, { "DORTHIN", "GO THERE" }, { "ANGREIFEN", "ATTACK" }, { "FEUER FREI", "FIRE AT WILL" }, { "FEUER AUS", "HOLD FIRE" }, { "HEILEN", "HEAL" },
    { "HALTEN", "STAY" }, { "ZU MIR", "TO ME" }, { "FOLGEN", "FOLLOW" }, { "EINSAMMELN", "COLLECT" },
    { "%s FOLGT", "%s: FOLLOWING" }, { "%s HÄLT DIE STELLUNG", "%s: HOLDING POSITION" }, { "%s IST UNTERWEGS", "%s: ON THE WAY" }, { "%s GREIFT AN", "%s: ATTACKING" }, { "%s KOMMT ZU DIR", "%s: COMING TO YOU" }, { "%s HOLT ES", "%s: FETCHING IT" },
    { "NIEMAND DA, DER FOLGEN KÖNNTE", "NOBODY THERE WHO COULD FOLLOW" }, { "%s: FEUER EINGESTELLT", "%s: HOLDING FIRE" }, { "%s: FEUER FREI", "%s: FIRING AT WILL" }, { "%s VERSORGT SICH", "%s: HEALING" },
    { "%s: NICHTS ZU HEILEN ODER KEINE MITTEL", "%s: NOTHING TO HEAL OR NOTHING TO HEAL WITH" }, { "%s SAMMELT EIN", "%s: COLLECTING" }, { "%s: NICHTS ZU HOLEN IN DER NÄHE", "%s: NOTHING TO COLLECT NEARBY" }, { "%s KOMMT DA NICHT HIN", "%s: CANNOT GET THERE" },
    { "HÄLT", "STAYING" }, { "UNTERWEGS", "ON THE WAY" }, { "GREIFT AN", "ATTACKING" }, { "KOMMT", "COMING" }, { "HOLT", "FETCHING" }, { "%s IST IN STELLUNG", "%s: IN POSITION" }, { "%s KOMMT NICHT WEITER", "%s: CANNOT GET ANY FURTHER" },
    { "%s HAT ES", "%s: GOT IT" }, { "%s KANN NICHT MEHR TRAGEN", "%s: CANNOT CARRY ANY MORE" }, { "%s: NICHTS MEHR ZU SEHEN", "%s: NOTHING LEFT TO SEE" },
    /* ---- buttons for the fingers: eight letters at most */
    { "PAUSE", "PAUSE" }, { "INVENTAR", "BAG" }, { "KARTE", "MAP" }, { "WERTE", "STATS" }, { "LAMPE", "LAMP" }, { "ANSICHT", "VIEW" }, { "SAMMELN", "RALLY" }, { "WAFFE", "WEAPON" }, { "LADEN", "RELOAD" }, { "SCHIEBEN", "PUSH" }, { "AKTION", "ACTION" },
    { "ZIEHEN", "PULL" }, { "ZU", "CLOSE" }, { "INFO", "INFO" }, { "ABLEGEN", "DROP" }, { "BENUTZEN", "USE" }, { "NEHMEN", "TAKE" }, { "FIGUR", "ME" }, { "HÖHER", "UP" }, { "TIEFER", "DOWN" }, { "FERTIG", "DONE" }, { "STANDARD", "RESET" },
    /* ---- help */
    { "SUPERHIREDGUNS - STEUERUNG", "SUPERHIREDGUNS - CONTROLS" }, { "\tCONTROLLER\tTASTATUR UND MAUS", "\tCONTROLLER\tKEYBOARD AND MOUSE" }, { "LAUFEN, RENNEN\tLINKER STICK\tW A S D, UMSCHALT", "WALK, RUN\tLEFT STICK\tW A S D, SHIFT" },
    { "UMSEHEN\tRECHTER STICK\tMAUS", "LOOK AROUND\tRIGHT STICK\tMOUSE" }, { "SCHIESSEN, BENUTZEN\tRT\tLINKE MAUSTASTE", "SHOOT, USE\tRT\tLEFT MOUSE BUTTON" },
    { "GRANATE: IN DIE HAND, DANN\tRT\tLINKE MAUSTASTE", "THROW GRENADE IN HAND\tRT\tLEFT MOUSE BUTTON" }, { "NACHLADEN\tLT, X\tRECHTE MAUSTASTE, R", "RELOAD\tLT, X\tRIGHT MOUSE BUTTON, R" },
    { "WAFFE WECHSELN\tKREUZ LINKS, RECHTS\tMAUSRAD", "CHANGE WEAPON\tD-PAD LEFT, RIGHT\tMOUSE WHEEL" }, { "NEHMEN, SCHALTEN, SCHIEBEN\tA\tE", "PICK UP, USE, OPEN, PUSH\tA\tE" }, { "BLOCK ZIEHEN\tDAVOR X\tDAVOR R", "PULL A BLOCK\tFACING IT: X\tFACING IT: R" },
    { "AUFTAUCHEN\tA HALTEN\tLEERTASTE", "SWIM UP\tHOLD A\tSPACE" }, { "INVENTAR, KARTE, WERTE\tY, BACK\tI, M, C", "BAG, MAP, STATS\tY, BACK\tI, M, C" }, { "  REITER WECHSELN\tKREUZ LINKS, RECHTS\tPFEILE, Q", "  CHANGE TAB\tD-PAD LEFT, RIGHT\tARROWS, Q" },
    { "  FENSTER ZU\tB\tESC", "  CLOSE THE WINDOW\tB\tESC" }, { "  INVENTAR: WÄHLEN\tKREUZ HOCH, RUNTER\tPFEILE, MAUSRAD", "  BAG: CHOOSE\tD-PAD UP, DOWN\tARROWS, MOUSE WHEEL" }, { "  IN DIE HAND NEHMEN\tA\tE, LINKE MAUSTASTE", "  TAKE INTO THE HAND\tA\tE, LEFT MOUSE BUTTON" },
    { "  ESSEN, HEILEN DIREKT\tRT\tLEERTASTE", "  EAT, HEAL AT ONCE\tRT\tSPACE" }, { "  ABLEGEN, INFO\tX, R3\tG, B", "  DROP, INFO\tX, R3\tG, B" }, { "  KARTE: SCHIEBEN, ZOOM\tLINKER STICK, LT, RT\tMAUS ZIEHEN, RAD", "  MAP: MOVE, ZOOM\tLEFT STICK, LT, RT\tDRAG, MOUSE WHEEL" },
    { "  EBENE, ZUR FIGUR\tKREUZ HOCH, RUNTER, A\tPFEILE, RECHTE TASTE", "  LEVEL, BACK TO ME\tD-PAD UP, DOWN, A\tARROWS, RIGHT BUTTON" }, { "FIGUR WECHSELN\tLB, RB\t1 2 3 4", "CHANGE CHARACTER\tLB, RB\t1 2 3 4" },
    { "TEAM FOLGT, WARTET\tB\tF", "TEAM FOLLOWS, WAITS\tB\tF" }, { "BEFEHLSRAD FÜR DAS TEAM\tB HALTEN, LINKER STICK\tF HALTEN, MAUS", "ORDER WHEEL\tHOLD B, LEFT STICK\tHOLD F, MOUSE" },
    { "TEAM: HIN, ANGRIFF, HOLEN\tKREUZ HOCH\tV, MITTLERE MAUSTASTE", "TEAM GO, ATTACK, FETCH\tD-PAD UP\tV, MIDDLE MOUSE BUTTON" }, { "TEAM BEI MIR SAMMELN\tKREUZ RUNTER\tN", "TEAM TO ME\tD-PAD DOWN\tN" }, { "HELMLAMPE\tR3\tL", "HELMET LAMP\tR3\tL" },
    { "BILDSCHIRMANSICHT\tLINKEN STICK DRÜCKEN\tTAB", "SCREEN LAYOUT\tPRESS LEFT STICK\tTAB" }, { "NUR IM TEST", "ONLY ON THE TEST GROUND" }, { "ANDERE KARTE\tBACK + LB, RB\tBILD AUF, BILD AB", "OTHER MAP\tBACK + LB, RB\tPAGE UP, PAGE DOWN" },
    { "TÜR TROTZDEM ÖFFNEN\tBACK + A\tT", "OPEN THE DOOR ANYWAY\tBACK + A\tT" }, { "MONSTER UMSCHALTEN\tBACK + R3\tF10", "MONSTERS ON, EASY, OFF\tBACK + R3\tF10" }, { "EFFEKTE, PIXEL, SPRACHE\tSTART, OPTIONEN\tF2, F3, F4", "EFFECTS, PIXELS, LANGUAGE\tSTART, OPTIONS\tF2, F3, F4" },
    { "KLANG", "SOUND" }, { "MUSIK WECHSELN, AUS\tBACK + HOCH, RUNTER\tF5", "CHANGE MUSIC, OFF\tBACK + UP, DOWN\tF5" }, { "LAUTSTÄRKE\tBACK + LINKS, RECHTS\tF8 EFFEKTE, F9 MUSIK", "VOLUME\tBACK + LEFT, RIGHT\tF8 EFFECTS, F9 MUSIC" },
    { "KLANGBILD, STEREO\tSTART, OPTIONEN\tF6 A500 / A1200, F7", "SOUND, STEREO\tSTART, OPTIONS\tF6 A500 / A1200, F7" }, { "KOOP: CONTROLLER ANSTECKEN, ER ÜBERNIMMT EINE FREIE FIGUR", "CO-OP: PLUG IN A CONTROLLER, IT TAKES A FREE CHARACTER" },
    { "EIGENE FIGUR, AUSSTEIGEN\tBACK + B", "OWN CHARACTER, LEAVE\tBACK + B" }, { "PAUSE, SPEICHERN, MENÜ\tSTART\tESC", "PAUSE, SAVE, MENU\tSTART\tESC" }, { "HILFE, VOLLBILD\tSTART, STEUERUNG\tF1, F11", "HELP, FULL SCREEN\tSTART, CONTROLS\tF1, F11" },
    { "SUPERHIREDGUNS - MIT DEN FINGERN", "SUPERHIREDGUNS - TOUCH" }, { "\tFINGER", "\tFINGERS" }, { "LAUFEN, RENNEN\tLINKS AUFLEGEN UND SCHIEBEN, WEITER = RENNEN", "WALK, RUN\tPUT DOWN ON THE LEFT AND PUSH, FURTHER = RUN" },
    { "UMSEHEN\tRECHTS WISCHEN", "LOOK AROUND\tSWIPE ON THE RIGHT" }, { "SCHIESSEN, BENUTZEN\tRECHTS KURZ TIPPEN", "SHOOT, USE\tTAP ON THE RIGHT" }, { "DAUERFEUER\tRECHTS LIEGEN LASSEN, WISCHEN ZIELT", "KEEP FIRING\tLEAVE THE FINGER ON THE RIGHT, SWIPE TO AIM" },
    { "AUFNEHMEN, SCHALTER, TÜR\tAKTION", "PICK UP, SWITCH, DOOR\tACTION" }, { "AUFTAUCHEN\tAKTION HALTEN", "SWIM UP\tHOLD ACTION" }, { "BLOCK SCHIEBEN, ZIEHEN\tDAVOR: SCHIEBEN, ZIEHEN", "PUSH, PULL A BLOCK\tFACING IT: PUSH, PULL" },
    { "NACHLADEN, NÄCHSTE WAFFE\tLADEN, WAFFE", "RELOAD, NEXT WEAPON\tRELOAD, WEAPON" }, { "FIGUR WECHSELN\tIHRE KLEINE ANSICHT ANTIPPEN", "CHANGE CHARACTER\tTAP THE SMALL VIEW" }, { "TEAM FOLGT, WARTET\tTEAM", "TEAM FOLLOWS, WAITS\tTEAM" },
    { "BEFEHLSRAD\tTEAM HALTEN, IN DIE RICHTUNG ZIEHEN", "ORDER WHEEL\tHOLD TEAM, DRAG IN THE DIRECTION" }, { "TEAM ZUM FADENKREUZ\tDORTHIN", "TEAM TO THE CROSSHAIR\tGO THERE" }, { "TEAM ZU MIR\tSAMMELN", "TEAM TO ME\tRALLY" },
    { "INVENTAR\tLISTE MIT DEM FINGER SCHIEBEN", "BAG\tMOVE THE LIST WITH A FINGER" }, { "KARTE\tEIN FINGER SCHIEBT, ZWEI ZOOMEN", "MAP\tONE FINGER MOVES, TWO ZOOM" }, { "EIN CONTROLLER KANN JEDERZEIT DAZUKOMMEN", "A CONTROLLER CAN JOIN AT ANY TIME" },
    /* ---- what can go wrong at the start */
    { "Datei fehlt: %s", "File missing: %s" }, { "Figur defekt: %s", "Damaged figure: %s" }, { "Datei defekt: %s", "Damaged file: %s" }, { "Keine Karten in %.200s", "No maps in %.200s" }, { "Unbekannte Fassung der Spieldaten", "Unknown edition of the game files" },
    { "Karte %d hat %d Bytes", "Map %d has %d bytes" }, { "OpenGL-Funktion fehlt: gl%s", "OpenGL function missing: gl%s" },
    { "kein OpenGL ES 3", "no OpenGL ES 3" },
    /* ---- first start under Windows */
    { "SuperHiredGuns braucht deine eigenen Dateien von Hired Guns (Amiga, 1993).\n\nWähle im nächsten Fenster eins davon aus:\n\n-  die fünf Disketten-Abbilder (ADF), alle zusammen markiert\n-  eine ZIP-Datei mit dem Spiel\n-  die Datei \"Hired Guns\" im Ordner der installierten Fassung\n\nDie Dateien werden einmal in den Ordner \"daten\" neben dem Programm kopiert.",
      "SuperHiredGuns needs your own copy of Hired Guns (Amiga, 1993).\n\nIn the next window choose one of these:\n\n-  the five disk images (ADF), all of them selected together\n-  a ZIP file with the game\n-  the file \"Hired Guns\" in the folder of the installed version\n\nThe files are copied once into the folder \"daten\" next to the program." },
    { "SuperHiredGuns braucht deine eigenen Dateien von Hired Guns (Amiga, 1993).\n\nWähle im nächsten Fenster eins davon aus:\n\n-  die fünf Disketten-Abbilder (ADF), alle zusammen markiert\n-  eine ZIP-Datei mit dem Spiel\n-  den Ordner der installierten Fassung\n\nDie Dateien werden einmal kopiert, das Original bleibt, wo es ist.",
      "SuperHiredGuns needs your own copy of Hired Guns (Amiga, 1993).\n\nIn the next window choose one of these:\n\n-  the five disk images (ADF), all of them selected together\n-  a ZIP file with the game\n-  the folder of the installed version\n\nThe files are copied once, the originals stay where they are." },
    { "Darin war keine vollständige Fassung von Hired Guns zu finden. Es müssen alle fünf Disketten dabei sein.", "No complete copy of Hired Guns was found in there. All five disks are needed." }, { "Hired Guns auswählen", "Choose Hired Guns" },
    /* ---- first start under Android, 49 letters at most */
    { "DAS SPIEL KANN NICHT STARTEN:", "THE GAME CANNOT START:" }, { "TIPPEN ODER A = SCHLIESSEN", "TAP OR A = CLOSE" }, { "SUCHE DIE SPIELDATEN ...", "LOOKING FOR THE GAME FILES ..." },
    { "NICHTS GEFUNDEN. KOPIEREN, DANN NOCHMAL TIPPEN.", "NOTHING FOUND. COPY THE FILES, THEN TAP AGAIN." }, { "DIE APP BRAUCHT DEINE EIGENEN SPIELDATEIEN:", "THE APP NEEDS YOUR OWN COPY OF THE GAME:" },
    { "DIE FÜNF DISKETTEN DES AMIGA-SPIELS (ADF)", "THE FIVE DISKS OF THE AMIGA GAME (ADF)" }, { "ODER DEN ORDNER DER INSTALLIERTEN FASSUNG,", "OR THE FOLDER OF THE INSTALLED VERSION," }, { "AUCH ALS ZIP-DATEI.", "ALSO AS A ZIP FILE." },
    { "1. NACH DOWNLOAD ODER DOCUMENTS KOPIEREN.", "1. COPY IT TO DOWNLOAD OR DOCUMENTS." }, { "2. TIPPEN ODER A: SUCHEN.", "2. TAP OR A: SEARCH." }, { "2. TIPPEN ODER A: ZUGRIFF AUF ALLE DATEIEN", "2. TAP OR A: ALLOW ACCESS TO ALL FILES," },
    { "   ERLAUBEN, DANN ZURÜCK ZUR APP.", "   THEN COME BACK TO THE APP." }, { "SIE WERDEN EINMAL IN DIE APP KOPIERT.", "THEY ARE COPIED INTO THE APP ONCE." },
};

const char *tr(const char *de)
{
    if (g_lang || !de || !*de) return de;
    for (size_t i = 0; i < sizeof TEXT / sizeof *TEXT; i++) if (TEXT[i].de[0] == de[0] && !strcmp(TEXT[i].de, de)) return TEXT[i].en;
    return de;
}
int text_count(void) { return (int)(sizeof TEXT / sizeof *TEXT); }
const char *text_pair(int i, bool en) { return en ? TEXT[i].en : TEXT[i].de; }
