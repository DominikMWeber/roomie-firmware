"""Inhalt (siehe roomie-assistant.txt) als Folge einzelner Seiten."""

from .ui.canvas import parse_markup, wrap_tokens
from .ui.layout import TEXT_LINES, TEXT_W

STEP_TITLES = [
    "Hol' Dir Deine Lieblingsklänge!",
    "Formatiere Deine SD-Karte richtig!",
    "Konvertiere mit mir Deine Klänge ins richtige Format!",
    "Benenne die Klänge richtig!",
]

MASCOT = ("mascot",)
CONVERT = ("convert",)


def lists(*boxes):
    return ("lists", boxes)


SOUNDS = ("5 KLANGDATEIEN", [
    "Klang für einen eingehenden Anruf (Spieldauer <3 Minuten)",
    "Klang für ausgehenden Anruf (Spieldauer <3 Minuten)",
    "Kurzer Klang nach Hochfahren (Spieldauer ca. 1 Sekunde)",
    "Kurzer Klang beim Ablehnen (Spieldauer ca. 1 Sekunde)",
    "Kurzer Klang für \"Anstupser\" (Spieldauer <5 Sekunden)",
], True)

FORMAT_STEPS = ("SD-KARTE FORMATIEREN", [
    "Verbinde das Kartenlesegerät mit Deinem Computer",
    "Stecke die SD-Karte in das Kartenlesegerät",
    "Klicke im Datei-Explorer unter \"Dieser PC\" mit Rechtsklick auf die SD-Karte",
    "Klicke auf *Formatieren*",
    "Wähle als Dateisystem *FAT32* und lass alle anderen Optionen unverändert",
    "Wenn Du möchtest: Vergib eine *Volumenbezeichnung* Deiner Wahl",
    "Klicke auf *Starten* und warte, bis die Formatierung abgeschlossen ist",
    "Entferne die SD-Karte aus dem Kartenlesegerät",
], True)

RAW_NAMES = ("DATEINAMEN", [
    "Klang für einen eingehenden Anruf: **in.raw**",
    "Klang für ausgehenden Anruf: **out.raw**",
    "Kurzer Klang nach Hochfahren: **startup.raw**",
    "Kurzer Klang beim Ablehnen: **reject.raw**",
    "Kurzer Klang für \"Anstupser\": **notify.raw**",
], True)


class Script:
    """Baut die lineare Seitenfolge; jede Seite = ein Gespraechsbalken voll Text."""

    def __init__(self):
        self.entries = []

    def say(self, step, stage, *texts, when=None, end=False, finished=False):
        for text in texts:
            lines = wrap_tokens(parse_markup(text), TEXT_W)
            for k in range(0, len(lines), TEXT_LINES):
                self.entries.append({"kind": "page", "step": step, "stage": stage,
                                     "lines": lines[k:k + TEXT_LINES], "wipe": False,
                                     "when": when, "end": False, "finished": finished})
        if end:
            self.entries[-1]["end"] = True

    def chapter(self, step):
        self.say(step, ("card", step), "%d. Schritt: %s" % (step, STEP_TITLES[step - 1]))
        self.entries[-1]["wipe"] = True

    def convert(self, step):
        self.entries.append({"kind": "convert", "step": step})


def build_script():
    s = Script()

    s.say(0, MASCOT,
          "Hey! Ich bin dein roomie-Assistent! Ich helfe Dir, Deine Lieblingsklänge "
          "vorzubereiten, damit Dein roomie diese lesen und abspielen kann!",
          "Den allerersten Schritt hast Du bereits erfolgreich absolviert: Dieses Skript "
          "mithilfe von Python auszuführen. Gut gemacht!")
    s.say(0, lists(("DAS BRAUCHST DU", [
        "2x fertig aufgebaute roomies inkl. USB-Kabel",
        "2x SD-Karte mit mindestens 128 MB",
        "1x Kartenlesegerät für Computer",
    ], False)), "Um loszulegen, brauchst Du Folgendes:")
    s.say(0, lists(("DEINE 4 SCHRITTE", ["Schritt: " + t for t in STEP_TITLES], True)),
          "Die folgenden Schritte müssen wir jetzt noch zusammen erledigen, damit Du Dein "
          "roomie verwenden kannst:")
    s.say(0, MASCOT,
          "Lass' uns mit Schritt 1 beginnen! Mit ENTER kannst Du Dich durch diesen "
          "Assistenten klicken.")

    s.chapter(1)
    s.say(1, MASCOT,
          "Als Erstes musst Du Dir ein paar Klänge besorgen, damit roomie diese abspielen "
          "kann. Im Internet findest Du beispielsweise kostenfreie Klangdateien zur freien "
          "Nutzung. Bitte verstoße hierbei nicht gegen rechtliche Vorgaben wie "
          "beispielsweise das Urheberrecht.")
    s.say(1, lists(SOUNDS),
          "Insgesamt brauchst Du **5 Klangdateien** mit folgenden Spieldauern:")
    s.say(1, lists(("ERLAUBTE FORMATE", ["MP3", "WAV", "FLAC", "OGG", "AAC", "M4A"], False)),
          "Achte darauf, dass die Klangdateien in einem der folgenden Formate vorliegen: "
          "**MP3, WAV, FLAC, OGG, AAC, M4A**.")
    s.say(1, MASCOT,
          "Wenn Du roomie zum ersten Mal einrichtest, wirst Du an dieser Stelle vermutlich "
          "einige Zeit brauchen, bis Du die richtigen Klänge gefunden hast. In diesem Fall "
          "schließ einfach das Fenster und starte den roomie-Assistenten nochmal neu, wenn "
          "Du so weit bist.")
    s.say(1, lists(SOUNDS),
          "Drücke ENTER, sobald Du alle 5 Klänge als Dateien auf Deinem Computer bereit "
          "hast.")

    s.chapter(2)
    s.say(2, MASCOT,
          "Super! Deine Klangdateien hast Du also bereits ausgesucht und als Dateien "
          "verfügbar.",
          "Als Nächstes musst Du die SD-Karten formatieren. Dies stellt sicher, dass Dein "
          "roomie und die SD-Karten die gleiche Sprache sprechen.")
    s.say(2, lists(FORMAT_STEPS),
          "Befolge die nachfolgenden Schritte für beide SD-Karten:",
          "Drücke ENTER, sobald Du beide SD-Karten erfolgreich formatiert hast.")

    s.chapter(3)
    s.say(3, lists(("ZIELFORMAT", [".raw", "PCM", "signed 16-bit", "mono"], False)),
          "Du hast beide SD-Karten erfolgreich formatiert, gut gemacht! Jetzt wird es noch "
          "ein bisschen technischer: Deine Klangdateien kann roomie leider noch nicht lesen, "
          "roomie benötigt die Klangdateien nämlich im folgenden Format:")
    s.say(3, MASCOT,
          "Aber keine Angst: Du brauchst die Klangdateien nicht selbst in *dieses* Format "
          "konvertieren - die Umwandlung mache ich jetzt für Dich.",
          "Falls Du aber ein Profi bist, verwende gerne ein Audiobearbeitungsprogramm wie "
          "beispielsweise *Audacity* und wandle die Klangdateien selbst um. Bearbeite die "
          "Audiodateien so, dass sich die maximale Lautstärke jeder Klangdatei bei ca. "
          "50%-60% des maximalen Wertebereichs befindet.")
    s.say(3, lists(("VORBEREITUNG", [
        "Lege Deine 5 Klangdateien im selben Ordner wie diesen Assistenten ab. Der "
        "Dateiname der einzelnen Dateien ist erst mal egal.",
        "Achte bitte darauf, dass sich außer den 5 Klangdateien und diesem Assistenten "
        "keine weiteren Inhalte und Dateien im Ordner befinden.",
    ], True)),
          "Wenn ich die Umwandlung für Dich erledigen soll, befolge die nachfolgenden "
          "Schritte:",
          "Drücke ENTER, sobald Du damit fertig bist.")
    s.convert(3)
    s.say(3, CONVERT,
          "Super! Das hat geklappt. Drücke ENTER, um mit dem letzten Schritt fortzufahren.",
          when="ok")
    s.say(3, CONVERT,
          "Schade! Das hat nicht geklappt. Bitte prüfe nochmal, ob Deine Klangdateien die "
          "besprochenen Voraussetzungen erfüllen. Drücke ENTER, um mich zu beenden. Starte "
          "mich dann bitte nochmal neu.",
          when="fail", end=True)

    s.chapter(4)
    s.say(4, MASCOT,
          "Fast geschafft! In diesem Ordner findest Du nun fünf weitere Klangdateien, die "
          "ich für Dich erstellt habe.")
    s.say(4, lists(RAW_NAMES),
          "Damit ich Deine Klangdateien den jeweiligen Funktionen zuordnen kann, müssen sie "
          "ganz bestimmte Namen besitzen:")
    s.say(4, lists(RAW_NAMES, ("SO GEHT'S", [
        "Wechsle im Datei-Explorer in die Detailansicht: Klicke oben auf *Ansicht*, dann "
        "auf *Details*",
        "Finde die von mir erzeugten Klangdateien im Format *.raw* und benenne diese wie "
        "beschrieben um.",
        "Kopiere die Klangdateien im .raw-Format auf beide SD-Karten",
    ], False)), "Drücke ENTER, sobald Du damit fertig bist.")

    s.say(4, MASCOT,
          "Herzlichen Glückwunsch! Auf Deinen SD-Karten sollten sich nun jeweils "
          "5 Klangdateien im .raw-Format befinden.",
          "Stecke die beiden SD-Karten in Deine beiden roomies. Folge für die weitere "
          "Inbetriebnahme den Anweisungen der Comic-Anleitung!",
          "Viel Spaß mit roomie!",
          finished=True, end=True)
    return s.entries
