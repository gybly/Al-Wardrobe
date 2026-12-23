#!/usr/bin/env bash
# Needs w64devkit (g++ on PATH) and the VISE SDK: ./build.sh <folder with vise.h>
set -e; cd "$(dirname "$0")"
g++ -std=c++20 -O2 -s -shared -static -I"$1" src/manager.cpp -o AlWardrobe.asi
