"""Layout (Bildschirm in Zeichen): passt in das Windows-Konsolenfenster (Standard 120x30)."""

W = 100             # Bildschirmbreite
H = 29              # Bildschirmhoehe (ohne Hinweiszeile darunter)
BOX_TOP = 0         # Gespraechsbalken am oberen Rand
BOX_H = 6
STAGE_TOP = 7       # Buehne: Maskottchen oder Infokasten
STAGE_H = H - STAGE_TOP - 1
TEXT_W = W - 4      # Textbreite im Gespraechsbalken
TEXT_LINES = BOX_H - 2
