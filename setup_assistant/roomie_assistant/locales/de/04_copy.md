<!-- Wortlaut des Autors, nicht umformulieren (nur Rechtschreibung prüfen).
     Format: siehe roomie_assistant/content.py -->

<!-- Titel, Aufgabentext und "{#raw_names}"-Umzug nach Schritt 3: Entwurf von Claude -->
# Kopiere Deine Klänge auf die SD-Karte!

::: mascot only=full
Fast geschafft! Jetzt haben wir Deine Klangdateien!
:::

<!-- Weiterer roomie: prüfen, ob die .raw-Dateien vom ersten Durchlauf noch da sind
     (Entwurf von Claude) -->
::: mascot only=next
Jetzt kommen Deine Klangdateien auf die neue SD-Karte. Zuerst schaue ich nach, ob sie noch alle
in diesem Ordner liegen.
:::

::: run check only=next
:::

::: check when=ok only=next
Super, alle 5 Klangdateien sind noch da!
:::

::: check when=fail only=next end
Mir fehlen leider Klangdateien, siehe unten. Lege sie wieder in diesen Ordner und versuche es mit
RÜCKTASTE nochmal. Oder wähle im Startmenü "roomie das erste Mal in Betrieb nehmen", dann
wandeln wir Deine Klänge nochmal um.
:::

::: task
## {#raw_names}

## SO GEHT'S
- Kopiere die Klangdateien im .raw-Format auf die SD-Karte

---
Jetzt bist Du dran: Kopiere die Klangdateien wie unten beschrieben auf die SD-Karte!\
Wenn die Klangdateien auf der SD-Karte sind, wähle ERLEDIGT.
:::

<!-- Der Abschluss ("Stecke die beiden SD-Karten ...") steht jetzt am Ende von Schritt 5;
     "Jetzt fehlt nur noch ...": Entwurf von Claude -->
::: mascot
Herzlichen Glückwunsch! Auf Deiner SD-Karte sollten sich nun 5 Klangdateien im
.raw-Format befinden. Jetzt fehlt nur noch die Firmware für Deinen roomie!
:::
