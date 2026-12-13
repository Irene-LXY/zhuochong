#!/bin/zsh
cd -- "${0:A:h}" || exit 1
exec python3 catmate_preview.py --open
