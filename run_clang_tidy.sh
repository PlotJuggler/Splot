#!/bin/bash -eu

script_dir=${0%/*}
ws_dir=$(realpath "$script_dir")

# Check if clangd-21 is available
if ! command -v clangd-21 &> /dev/null; then
  echo "Error: clangd-21 is not installed or not in PATH."
  echo ""
  echo "To install clangd-21 on Ubuntu/Debian, visit:"
  echo "  https://apt.llvm.org/"
  echo ""
  echo "Quick install instructions:"
  echo "  wget https://apt.llvm.org/llvm.sh"
  echo "  chmod +x llvm.sh"
  echo "  sudo ./llvm.sh 21"
  echo "  sudo apt install clangd-21 clang-tidy-21"
  exit 1
fi

# Display help message if --help is passed as an argument
if [[ "${1:-}" == "--help" ]]; then
  echo "Usage: $(basename "$0") [build_path]"
  echo "Run clang-tidy on the Splot source files."
  echo
  echo "Arguments:"
  echo "  build_path   Path to build directory containing compile_commands.json (default: build)"
  exit 0
fi

cmake_build_path="$ws_dir/${1:-build}"

# Paths to check
clang_tidy_paths="$ws_dir/src $ws_dir/include"

# Paths to skip (external dependencies, generated files, etc.)
skip_list=(
  "$ws_dir/external"
  "$ws_dir/build"
  "$ws_dir/build-*"
)

skip_paths=()
for path in "${skip_list[@]}"; do
  skip_paths+=(-not -path "$path/*")
done

## check that the file compile_commands.json exists
if [ ! -f "$cmake_build_path/compile_commands.json" ]; then
  echo "Error: compile_commands.json not found in $cmake_build_path"
  echo "Please build the project first with CMake to generate compile_commands.json"
  echo ""
  echo "Example:"
  echo "  mkdir -p build && cd build"
  echo "  cmake .. -DCMAKE_EXPORT_COMPILE_COMMANDS=ON"
  echo "  cmake --build ."
  exit 1
fi

echo "-----------------------------------------------------------"
echo "Running clang-tidy on Splot source files"
echo " Source paths: $clang_tidy_paths"
echo " Build path: $cmake_build_path"
echo " Skipping paths:"
for path in "${skip_list[@]}"; do
  echo "   $path"
done
echo "-----------------------------------------------------------"

# Find all .cpp, .hpp, .h files in src/ and include/, excluding skip paths
find "$ws_dir/src" "$ws_dir/include" \( -name '*.cpp' -o -name '*.hpp' -o -name '*.h' \) "${skip_paths[@]}" -print0 \
  | xargs -0 -n 1 -P $(nproc) bash -c '
    set -o pipefail
    echo "Checking: $@"
    cd "'"$ws_dir"'" && clangd-21 \
      --log=error \
      --clang-tidy \
      --compile-commands-dir="'"$cmake_build_path"'" \
      --check-locations=false \
      --check="$@" \
      2>&1 | grep -v "^I\[" | sed "s/^/  /"
    ' _

echo "-----------------------------------------------------------"
echo "Clang-tidy complete."
echo "-----------------------------------------------------------"
