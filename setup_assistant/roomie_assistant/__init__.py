"""roomie assistant: guides the user through setting up the roomie sound files."""

from pathlib import Path

# The assistant's folder (ZIP root): the user's sound files live here.
APP_DIR = Path(__file__).resolve().parent.parent
