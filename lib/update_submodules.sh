#!/bin/bash
#
# update_submodules.sh
# --------------------
# Updates all git submodules to their latest remote commits.
# Commits the updated submodule pointers in the main repository.
# Waits for user input before closing.
#
# Usage:
#   ./update_submodules.sh
#

set -e  # Exit immediately if a command fails
set -u  # Treat unset variables as an error

echo "Updating git submodules to latest remote commits..."
echo

# Initialize submodules if not yet done
git submodule update --init --recursive

# Fetch and merge latest commits from each submodule's remote
git submodule update --remote --merge

echo
echo "Submodules updated successfully."

# Check if any changes were made
if [[ -n "$(git status --porcelain)" ]]; then
    echo "Committing updated submodule references..."
    git add .
    git commit -m "Update all submodules to latest remote commits"
    echo "Commit created."
else
    echo "No submodule updates found. Everything is up to date."
fi

echo
echo "Done."
echo
read -p "Press ENTER to exit..."

