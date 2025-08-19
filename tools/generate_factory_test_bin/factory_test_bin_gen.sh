#!/bin/bash
set -e

# Save the current directory
CUR_DIR=$(pwd)

# Default tag if not provided
TAG=${1:-v5.4.2}

# Check if ESP-IDF environment is initialized
if [ -z "$IDF_PATH" ]; then
    echo "Please run: source /path/to/esp-idf/export.sh first"
    exit 1
fi

# ---------------------------
# Create timestamped working directory
# ---------------------------
TIME_STR=$(date +%Y%m%d-%H%M%S)
WORK_DIR="$CUR_DIR/TBR-Factory-Test-$TIME_STR"
FIRMWARE_DIR="$WORK_DIR/firmwares"

mkdir -p "$FIRMWARE_DIR"
echo "Created working directory: $WORK_DIR"

# ---------------------------
# Prepare ESP-IDF environment
# ---------------------------
env_prepare() {
    echo "ESP-IDF path: $IDF_PATH"
    echo "Target tag: $TAG"

    cd "$IDF_PATH"

    git fetch
    git checkout "$TAG"

    git submodule update --init --recursive

    unset IDF_PYTHON_ENV_PATH
    ./install.sh
    . ./export.sh
}

# ---------------------------
# Build OpenThread RCP
# ---------------------------
build_rcp() {
    echo "Building OpenThread RCP (ESP32-H2)..."
    cd "$IDF_PATH/examples/openthread/ot_rcp" || {
        echo "Directory not found: $IDF_PATH/examples/openthread/ot_rcp"
        exit 1
    }

    idf.py set-target esp32h2
    idf.py build
}

# ---------------------------
# Build OpenThread CLI with autostart enabled
# ---------------------------
build_cli() {
    echo "Building OpenThread CLI (ESP32-H2) with custom default config..."

    cd "$IDF_PATH/examples/openthread/ot_cli" || {
        echo "Directory not found: $IDF_PATH/examples/openthread/ot_cli"
        exit 1
    }

    cp "$CUR_DIR/tools/generate_factory_test_bin/sdkconfig.default.enable_autostart" .

    idf.py -D SDKCONFIG_DEFAULTS="sdkconfig.default.enable_autostart;sdkconfig.defaults" set-target esp32h2 
    idf.py build
    idf.py merge-bin

    # Copy merged binary to firmwares directory
    if [ -f build/merged-binary.bin ]; then
        cp build/merged-binary.bin "$FIRMWARE_DIR/ot_cli_firmware.bin"
        echo "Copied merged CLI firmware to $FIRMWARE_DIR/ot_cli_firmware.bin"
    fi

    rm -f sdkconfig.default.enable_autostart
}

# ---------------------------
# Build Thread Border Router and merge firmware
# ---------------------------
build_tbr() {
    echo "Building Thread Border Router (ESP32-S3)..."
    cd "$CUR_DIR/examples/basic_thread_border_router" || {
        echo "Directory not found: $CUR_DIR/examples/basic_thread_border_router"
        exit 1
    }

    idf.py set-target esp32s3
    idf.py build
    idf.py merge-bin

    # Copy merged binary to firmwares directory
    if [ -f build/merged-binary.bin ]; then
        cp build/merged-binary.bin "$FIRMWARE_DIR/ot_br_firmware.bin"
        echo "Copied merged TBR firmware to $FIRMWARE_DIR/ot_br_firmware.bin"
    fi
}

# ---------------------------
# Copy README_factory_test.md
# ---------------------------
copy_readme() {
    README_SRC="$CUR_DIR/examples/basic_thread_border_router/README_factory_test.md"
    README_DST="$WORK_DIR/README_factory_test.md"

    if [ -f "$README_SRC" ]; then
        cp "$README_SRC" "$README_DST"
        echo "Copied README_factory_test.md to $WORK_DIR"
    fi
}

# ---------------------------
# Main execution
# ---------------------------
env_prepare
build_rcp
build_cli
build_tbr
copy_readme

# Return to original directory
cd "$CUR_DIR"
echo "All builds completed. Firmwares are in $FIRMWARE_DIR"
