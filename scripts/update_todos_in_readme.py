import os
import re

# Base directory: parent of "scripts"
BASE_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# Folders to search
folders = ["lib", "src", "include", "scripts"]

# Regex to match TODO comments in Python (#) and C/C++ (//)
todo_pattern = re.compile(r"(?:#|//)\s*TODO[: ](.*)")

todos = []

# 1. TODOs from TODOs.txt (always first)
todos_txt_path = os.path.join(BASE_DIR, "TODOs.txt")
if os.path.exists(todos_txt_path):
    with open(todos_txt_path, "r", encoding="utf-8", errors="ignore") as f:
        for lineno, line in enumerate(f, start=1):
            if line.strip():
                todos.append(f"- `TODOs.txt:{lineno}` {line.strip()}")

# 2. TODOs from source files
for folder in folders:
    folder_path = os.path.join(BASE_DIR, folder)
    if not os.path.exists(folder_path):
        continue

    for root, _, files in os.walk(folder_path):
        for file in files:
            if file.endswith((".c", ".h", ".cpp", ".hpp", ".py")):
                filepath = os.path.join(root, file)
                relpath = os.path.relpath(filepath, BASE_DIR)  # relative path for README
                with open(filepath, "r", encoding="utf-8", errors="ignore") as f:
                    for lineno, line in enumerate(f, start=1):
                        match = todo_pattern.search(line)
                        if match:
                            todos.append(f"- `{relpath}:{lineno}` {match.group(1).strip()}")

# README.md path at project root
readme_path = os.path.join(BASE_DIR, "README.md")

header = "## TODOs\n\n"

if todos:
    content = header + "\n".join(todos) + "\n"
else:
    content = header + "_No TODOs found._\n"

# Update README.md without overwriting other sections
if os.path.exists(readme_path):
    with open(readme_path, "r", encoding="utf-8") as f:
        readme_content = f.read()
    # Replace old TODO section if present
    if "## TODOs" in readme_content:
        readme_content = re.sub(r"## TODOs[\s\S]*", content, readme_content)
    else:
        readme_content += "\n" + content
else:
    readme_content = "# Project\n\n" + content

with open(readme_path, "w", encoding="utf-8") as f:
    f.write(readme_content)

print(f"Extracted {len(todos)} TODOs into {readme_path}")

