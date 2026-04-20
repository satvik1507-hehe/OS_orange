#!/bin/bash
# run_all.sh — Build, test, and capture all screenshots for PES-VCS lab
# Run inside the Docker container

set -e

export PES_AUTHOR="Satvik Lokesh <PES1UG24CS423>"

echo "=============================================="
echo "  PES-VCS Lab — Full Build & Test Run"
echo "  Author: $PES_AUTHOR"
echo "=============================================="
echo ""

# ── Clean build ──────────────────────────────────────────────────────────────
echo ">>> Cleaning previous build..."
make clean 2>/dev/null || true
echo ""

# ── Build everything ─────────────────────────────────────────────────────────
echo ">>> Building all targets..."
make all
echo ""
echo "Build successful!"
echo ""

# ══════════════════════════════════════════════════════════════════════════════
# PHASE 1: Object Store
# ══════════════════════════════════════════════════════════════════════════════
echo "=============================================="
echo "  PHASE 1: Content-Addressable Object Store"
echo "=============================================="
echo ""

echo ">>> Screenshot 1A: Running test_objects..."
echo "-------------------------------------------"
./test_objects
echo "-------------------------------------------"
echo ""

echo ">>> Screenshot 1B: Sharded directory structure..."
echo "-------------------------------------------"
find .pes/objects -type f
echo "-------------------------------------------"
echo ""

# Clean up for Phase 2
rm -rf .pes

# ══════════════════════════════════════════════════════════════════════════════
# PHASE 2: Tree Objects
# ══════════════════════════════════════════════════════════════════════════════
echo "=============================================="
echo "  PHASE 2: Tree Serialization"
echo "=============================================="
echo ""

echo ">>> Screenshot 2A: Running test_tree..."
echo "-------------------------------------------"
./test_tree
echo "-------------------------------------------"
echo ""

echo ">>> Screenshot 2B: Raw tree object (xxd)..."
echo "-------------------------------------------"
TREE_OBJ=$(find .pes/objects -type f | head -1)
if [ -n "$TREE_OBJ" ]; then
    xxd "$TREE_OBJ" | head -20
else
    echo "(No tree objects found after test_tree — this is expected since test_tree only tests serialize/parse)"
fi
echo "-------------------------------------------"
echo ""

# Clean up for Phase 3
rm -rf .pes

# ══════════════════════════════════════════════════════════════════════════════
# PHASE 3: Staging Area (Index)
# ══════════════════════════════════════════════════════════════════════════════
echo "=============================================="
echo "  PHASE 3: Staging Area (Index)"
echo "=============================================="
echo ""

# Create test workspace
WORKDIR=$(mktemp -d)
cp pes "$WORKDIR/"
cd "$WORKDIR"

echo ">>> Screenshot 3A: pes init → pes add → pes status..."
echo "-------------------------------------------"
./pes init
echo "hello" > file1.txt
echo "world" > file2.txt
./pes add file1.txt file2.txt
./pes status
echo "-------------------------------------------"
echo ""

echo ">>> Screenshot 3B: cat .pes/index..."
echo "-------------------------------------------"
cat .pes/index
echo "-------------------------------------------"
echo ""

# Clean up
cd /app
rm -rf "$WORKDIR"
rm -rf .pes

# ══════════════════════════════════════════════════════════════════════════════
# PHASE 4: Commits and History
# ══════════════════════════════════════════════════════════════════════════════
echo "=============================================="
echo "  PHASE 4: Commits and History"
echo "=============================================="
echo ""

# Create test workspace
WORKDIR=$(mktemp -d)
cp pes "$WORKDIR/"
cd "$WORKDIR"

./pes init

echo "Hello" > hello.txt
./pes add hello.txt
./pes commit -m "Initial commit"

echo "World" >> hello.txt
./pes add hello.txt
./pes commit -m "Add world"

echo "Goodbye" > bye.txt
./pes add bye.txt
./pes commit -m "Add farewell"

echo ">>> Screenshot 4A: pes log with three commits..."
echo "-------------------------------------------"
./pes log
echo "-------------------------------------------"
echo ""

echo ">>> Screenshot 4B: find .pes -type f | sort..."
echo "-------------------------------------------"
find .pes -type f | sort
echo "-------------------------------------------"
echo ""

echo ">>> Screenshot 4C: Reference chain..."
echo "-------------------------------------------"
echo "HEAD:"
cat .pes/HEAD
echo "refs/heads/main:"
cat .pes/refs/heads/main
echo "-------------------------------------------"
echo ""

# Clean up
cd /app
rm -rf "$WORKDIR"
rm -rf .pes

# ══════════════════════════════════════════════════════════════════════════════
# INTEGRATION TEST
# ══════════════════════════════════════════════════════════════════════════════
echo "=============================================="
echo "  FULL INTEGRATION TEST"
echo "=============================================="
echo ""

echo ">>> Running make test-integration..."
echo "-------------------------------------------"
make test-integration
echo "-------------------------------------------"
echo ""

echo "=============================================="
echo "  ALL TESTS COMPLETED SUCCESSFULLY!"
echo "=============================================="
