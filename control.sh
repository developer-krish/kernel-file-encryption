#!/bin/bash

# Configuration
MODULE_NAME="enc_module"
KO_FILE="enc_module.ko"

# Get absolute path to the .ko file
SCRIPT_DIR=$(cd "$(dirname "${BASH_SOURCE[0]}")" &> /dev/null && pwd)
KO_PATH="$SCRIPT_DIR/$KO_FILE"

# Sysfs path for the parameter
PARAM_FILE="/sys/module/${MODULE_NAME}/parameters/target_dir"

command="$1"
arg="$2"

case "$command" in
    get)
        if lsmod | grep -q "$MODULE_NAME"; then
            cat "$PARAM_FILE"
        else
            echo "Module NOT Loaded"
            exit 1
        fi
        ;;
    
    set)
        if [ -z "$arg" ]; then
            echo "Error: No directory specified."
            exit 1
        fi
        
        # Check if .ko file exists
        if [ ! -f "$KO_PATH" ]; then
            echo "Error: $KO_FILE not found at $KO_PATH"
            exit 1
        fi

        # Unload if already loaded (to ensure clean state)
        if lsmod | grep -q "$MODULE_NAME"; then
            rmmod "$MODULE_NAME"
        fi

        # Load with new parameter
        insmod "$KO_PATH" target_dir="$arg"

        if [ $? -eq 0 ]; then
            echo "Success: Module loaded with target=$arg"
        else
            echo "Error: Failed to load module"
            exit 1
        fi
        ;;
        
    unload)
        if lsmod | grep -q "$MODULE_NAME"; then
            rmmod "$MODULE_NAME"
            echo "Success: Module unloaded"
        else
            echo "Module was not loaded"
        fi
        ;;
        
    *)
        echo "Usage: $0 {get|set <path>|unload}"
        exit 1
        ;;
esac
