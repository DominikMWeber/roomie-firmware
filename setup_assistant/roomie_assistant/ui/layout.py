"""Layout (screen in characters): fits the Windows console window (default 120x30)."""

W = 100             # screen width
H = 29              # screen height (without the hint row below)
BOX_TOP = 0         # dialog box at the top
BOX_H = 6
STAGE_TOP = 7       # stage: mascot or info box
STAGE_H = H - STAGE_TOP - 1
TEXT_W = W - 4      # text width in the dialog box
TEXT_LINES = BOX_H - 2
