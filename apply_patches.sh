#!/usr/bin/env bash
# Applies patches to submodule working directories to fix iOS Simulator builds.
# These patches are NOT committed to the submodules — they only modify the working tree.
# Run this script once after cloning / updating submodules.

set -e

REPO_ROOT="$(cd "$(dirname "$0")" && pwd)"
PATCHES_DIR="$REPO_ROOT/patches"

apply_if_needed() {
    local submodule_dir="$1"
    local patch_file="$2"
    local check_file="$3"
    local already_applied_str="$4"

    cd "$submodule_dir"
    if grep -qF "$already_applied_str" "$check_file" 2>/dev/null; then
        echo "Already applied: $(basename "$patch_file")"
    else
        echo "Applying: $(basename "$patch_file")"
        git apply --whitespace=nowarn "$patch_file"
    fi
    cd "$REPO_ROOT"
}

apply_if_needed \
    "$REPO_ROOT/Frameworks/SDL" \
    "$PATCHES_DIR/SDL_simulator_fix.patch" \
    "src/render/SDL_render.c" \
    "(float)draw_last"

apply_if_needed \
    "$REPO_ROOT/Frameworks/SDL_image" \
    "$PATCHES_DIR/SDL_image_simulator_fix.patch" \
    "Xcode/SDL_image.xcodeproj/project.pbxproj" \
    "PLATFORM[sdk=iphonesimulator*]"

apply_if_needed \
    "$REPO_ROOT/Frameworks/SDL_mixer" \
    "$PATCHES_DIR/SDL_mixer_simulator_fix.patch" \
    "Xcode/SDL_mixer.xcodeproj/project.pbxproj" \
    "PLATFORM[sdk=iphonesimulator*]"

apply_if_needed \
    "$REPO_ROOT/Frameworks/SDL_ttf" \
    "$PATCHES_DIR/SDL_ttf_simulator_fix.patch" \
    "Xcode/SDL_ttf.xcodeproj/project.pbxproj" \
    "PLATFORM[sdk=iphonesimulator*]"

echo "All patches applied."
