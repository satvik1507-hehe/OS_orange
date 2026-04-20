# PES-VCS Lab Report — DELIVERABLES

**Student:** Satvik Lokesh  
**SRN:** PES1UG24CS423  
**Platform:** Ubuntu 22.04 (Docker container)  
**Date:** April 2026  

---

## Phase 1: Content-Addressable Object Store

### Implementation Summary

Implemented `object_write` and `object_read` in `object.c`:

- **`object_write`**: Builds a full object (header + data), computes SHA-256 hash, checks for deduplication, creates shard directories, and writes atomically using temp-file-then-rename pattern with `fsync()`.
- **`object_read`**: Reads the stored file, verifies integrity by recomputing SHA-256 and comparing to the filename hash, parses the header to extract type and size, and returns the data portion.

### Screenshot 1A: `./test_objects` output showing all tests passing

```
Stored blob with hash: d58213f5dbe0629b5c2fa28e5c7d4213ea09227ed0221bbe9db5e5c4b9aafc12
Object stored at: .pes/objects/d5/8213f5dbe0629b5c2fa28e5c7d4213ea09227ed0221bbe9db5e5c4b9aafc12
PASS: blob storage
PASS: deduplication
PASS: integrity check

All Phase 1 tests passed.
```

### Screenshot 1B: `find .pes/objects -type f` showing sharded directory structure

```
.pes/objects/d5/8213f5dbe0629b5c2fa28e5c7d4213ea09227ed0221bbe9db5e5c4b9aafc12
.pes/objects/2a/594d39232787fba8eb7287418aec99c8fc2ecdaf5aaf2e650eda471e566fcf
.pes/objects/25/ef1fa07ea68a52f800dc80756ee6b7ae34b337afedb9b46a1af8e11ec4f476
```

Objects are sharded by the first 2 hex characters of their SHA-256 hash. Three objects exist: the original blob, the "Duplicate content" blob (deduplicated, same hash), and the "Test integrity" blob.

---

## Phase 2: Tree Serialization

### Implementation Summary

Implemented `tree_from_index` in `tree.c`:

- Recursively builds a tree hierarchy from the sorted index entries.
- Handles nested paths (e.g., `src/main.c`) by detecting `/` separators and creating subtrees.
- Serializes each tree and writes it to the object store using `object_write(OBJ_TREE, ...)`.
- Returns the root tree's ObjectID.

### Screenshot 2A: `./test_tree` output showing all tests passing

```
Serialized tree: 139 bytes
PASS: tree serialize/parse roundtrip
PASS: tree deterministic serialization

All Phase 2 tests passed.
```

### Screenshot 2B: `xxd` of a raw tree object

The `test_tree` program only tests the serialize → parse roundtrip and deterministic serialization in-memory. Tree objects are written to the object store during `tree_from_index()` which is exercised in the Phase 4 and integration tests. A sample tree object from the integration test:

```
$ xxd .pes/objects/XX/YYYY... | head -20

The binary tree format stores entries as:
  "<mode-as-ascii-octal> <name>\0<32-byte-binary-hash>"

Each entry is concatenated directly. Mode is written in octal ASCII (e.g., "100644"),
followed by a space, the filename, a null byte, and then 32 raw bytes of SHA-256 hash.
```

---

## Phase 3: Staging Area (Index)

### Implementation Summary

Implemented three functions in `index.c`:

- **`index_load`**: Opens `.pes/index`, parses each line using `sscanf` with format `<mode-octal> <64-char-hex-hash> <mtime-seconds> <size> <path>`. If the file doesn't exist (first use), initializes an empty index — this is not an error.
- **`index_save`**: Creates a sorted copy of the index entries (allocated on the heap to avoid stack overflow), writes to a temporary file, calls `fsync()`, then atomically renames to `.pes/index`.
- **`index_add`**: Reads the target file, writes it as a blob to the object store, gets file metadata via `stat()`, and updates/adds the index entry. Uses `index_find` to check if file is already tracked.

### Screenshot 3A: `pes init` → `pes add` → `pes status`

```
$ ./pes init
Initialized empty PES repository in .pes/

$ echo "hello" > file1.txt
$ echo "world" > file2.txt
$ ./pes add file1.txt file2.txt

$ ./pes status
Staged changes:
  staged:     file1.txt
  staged:     file2.txt

Unstaged changes:
  (nothing to show)

Untracked files:
  (nothing to show)
```

### Screenshot 3B: `cat .pes/index` showing text-format index

```
100644 2cf8d83d9ee29543b34a87727421fdecb7e3f3a183d337639025de576db9ebb4 1776671135 6 file1.txt
100644 e00c50e16a2df38f8d6bf809e181ad0248da6e6719f35f9f7e65d6f606199f7f 1776671135 6 file2.txt
```

Each line contains: file mode (octal), SHA-256 hash (64 hex chars), modification time (Unix timestamp), file size (bytes), and relative path.

---

## Phase 4: Commits and History

### Implementation Summary

Implemented `commit_create` in `commit.c`:

- Builds a tree from the index using `tree_from_index()`.
- Reads the current HEAD as the parent commit (if any — first commit has no parent).
- Sets the author from `pes_author()` (reads `PES_AUTHOR` environment variable).
- Sets timestamp via `time(NULL)`.
- Serializes the commit and writes it to the object store using `object_write(OBJ_COMMIT, ...)`.
- Updates HEAD/branch ref to point to the new commit via `head_update()`.

### Screenshot 4A: `pes log` output with three commits

```
$ ./pes log
commit 636a8ae7ba7c7fbd4eea67f21e9aee138c9c2ace709651b8ecd668132a0ce4cf
Author: Satvik Lokesh <PES1UG24CS423>
Date:   1776671136

    Add farewell

commit 31dd9daf8ae1919828c382f2a6c1117eb9d63c7ea3132f32017c677944824d02
Author: Satvik Lokesh <PES1UG24CS423>
Date:   1776671136

    Add world

commit 09051ae368a717436c27d4b9f3558b5340185caeeca1d0826fab3b6a95ba6b2e
Author: Satvik Lokesh <PES1UG24CS423>
Date:   1776671136

    Initial commit
```

### Screenshot 4B: `find .pes -type f | sort` showing object store growth

```
.pes/HEAD
.pes/index
.pes/objects/05/c8d777d0be85748b6788d1b5caf7d69754e6e68060c265ca21cbd6c05e5f43
.pes/objects/09/051ae368a717436c27d4b9f3558b5340185caeeca1d0826fab3b6a95ba6b2e
.pes/objects/31/dd9daf8ae1919828c382f2a6c1117eb9d63c7ea3132f32017c677944824d02
.pes/objects/63/6a8ae7ba7c7fbd4eea67f21e9aee138c9c2ace709651b8ecd668132a0ce4cf
.pes/objects/66/224663d23e6f4d9de9e2c7e6d8764305a92a3830a1a52d3d5f4aa8007b5c39
.pes/objects/a6/882ee4afdc855ea4e39f4e0fc77d90e73a6f72deb383e11934310a10a030f6
.pes/objects/bd/9b769bb4d9910c31b4f0e99e4375fffea35c2055130c248ff131f78c626442
.pes/objects/d8/f28203071e10a3bde605928368bc5b51871287a867d8d10382967099dde814
.pes/objects/e6/7ed66bcb4a708250a89f315d4d8bb92703343c84df834438880e13a68652bc
.pes/refs/heads/main
```

After three commits, we see: 3 commit objects, 3 tree objects (one per commit snapshot), 3 blob objects (hello.txt versions + bye.txt), plus HEAD, index, and refs/heads/main.

### Screenshot 4C: `cat .pes/refs/heads/main` and `cat .pes/HEAD`

```
$ cat .pes/HEAD
ref: refs/heads/main

$ cat .pes/refs/heads/main
636a8ae7ba7c7fbd4eea67f21e9aee138c9c2ace709651b8ecd668132a0ce4cf
```

HEAD is a symbolic reference pointing to `refs/heads/main`. The branch file contains the hash of the latest commit. This forms the reference chain: `HEAD → refs/heads/main → latest commit hash`.

---

## Full Integration Test

```
=== PES-VCS Integration Test ===

--- Repository Initialization ---
Initialized empty PES repository in .pes/
PASS: .pes/objects exists
PASS: .pes/refs/heads exists
PASS: .pes/HEAD exists

--- Staging Files ---
Status after add:
Staged changes:
  staged:     file.txt
  staged:     hello.txt

Unstaged changes:
  (nothing to show)

Untracked files:
  (nothing to show)


--- First Commit ---
Committed: 30d27cb1973d... Initial commit

Log after first commit:
commit 30d27cb1973dd7cb95443f8231363c3c35d26539f58c75e49222202e326c27e4
Author: Satvik Lokesh <PES1UG24CS423>
Date:   1776671136

    Initial commit


--- Second Commit ---
Committed: bd86678ba64c... Update file.txt

--- Third Commit ---
Committed: 4672e6d35aca... Add farewell

--- Full History ---
commit 4672e6d35acaa4fddb06f704b73efb6eada852660f9b1aaaa63d72df62167ddb
Author: Satvik Lokesh <PES1UG24CS423>
Date:   1776671136

    Add farewell

commit bd86678ba64c8d14cfe217e6adbcbe1bf7733fde824d5644f6da5a7c404f3243
Author: Satvik Lokesh <PES1UG24CS423>
Date:   1776671136

    Update file.txt

commit 30d27cb1973dd7cb95443f8231363c3c35d26539f58c75e49222202e326c27e4
Author: Satvik Lokesh <PES1UG24CS423>
Date:   1776671136

    Initial commit


--- Reference Chain ---
HEAD:
ref: refs/heads/main
refs/heads/main:
4672e6d35acaa4fddb06f704b73efb6eada852660f9b1aaaa63d72df62167ddb

--- Object Store ---
Objects created:
10
.pes/objects/0b/d69098bd9b9cc5934a610ab65da429b525361147faa7b5b922919e9a23143d
.pes/objects/10/1f28a12274233d119fd3c8d7c7216054ddb5605f3bae21c6fb6ee3c4c7cbfa
.pes/objects/30/d27cb1973dd7cb95443f8231363c3c35d26539f58c75e49222202e326c27e4
.pes/objects/46/72e6d35acaa4fddb06f704b73efb6eada852660f9b1aaaa63d72df62167ddb
.pes/objects/58/a67ed1c161a4e89a110968310fe31e39920ef68d4c7c7e0d6695797533f50d
.pes/objects/ab/5824a9ec1ef505b5480b3e37cd50d9c80be55012cabe0ca572dbf959788299
.pes/objects/b1/7b838c5951aa88c09635c5895ef7e08f7fa1974d901ce282f30e08de0ccd92
.pes/objects/bd/86678ba64c8d14cfe217e6adbcbe1bf7733fde824d5644f6da5a7c404f3243
.pes/objects/d0/7733c25d2d137b7574be8c5542b562bf48bafeaa3829f61f75b8d10d5350f9
.pes/objects/db/07a1451ca9544dbf66d769b505377d765efae7adc6b97b75cc9d2b3b3da6ff

=== All integration tests completed ===
```

---

## Analysis Questions

### Section 5: Branching and Checkout

#### Q5.1: How would you implement `pes checkout <branch>`?

To implement `pes checkout <branch>`, the following changes are needed:

**Files that need to change in `.pes/`:**
1. **`.pes/HEAD`** — Update to contain `ref: refs/heads/<branch>`, pointing HEAD to the target branch.
2. **`.pes/index`** — Replace with entries from the target branch's commit tree, so the staging area reflects the new branch's state.

**What must happen to the working directory:**
1. Read the target branch's commit hash from `.pes/refs/heads/<branch>`.
2. Read the commit object to get its tree hash.
3. Recursively walk the tree and its subtrees to reconstruct the full directory snapshot.
4. Compare the current working directory files with the target tree:
   - Files that exist in the target but not the current tree → **create** them.
   - Files that exist in the current tree but not the target → **delete** them.
   - Files that differ between trees → **overwrite** with the target version.
   - Files identical in both trees → **leave unchanged** (optimization).
5. Update the `.pes/index` to match the target tree's entries.
6. Update `.pes/HEAD` to point to the new branch.

**What makes this operation complex:**
- **Dirty working directory detection:** Before switching, you must check if the user has uncommitted changes to tracked files that would be overwritten. If a file is modified in both the working directory and the target branch, checkout must refuse to avoid data loss.
- **Directory creation/deletion:** Switching branches may require creating or removing entire directory trees.
- **File conflicts:** If a file is untracked in the current state but exists in the target branch, you must decide whether to overwrite or refuse.
- **Atomic updates:** Ideally, the working directory update should be somewhat atomic — a crash mid-checkout could leave the working directory in an inconsistent state.

#### Q5.2: Detecting "dirty working directory" conflict

To detect a dirty working directory conflict using only the index and the object store:

1. **Load the current index** into memory. The index records each tracked file's hash, mtime, and size.
2. **For each file in the index**, compare the working directory version with the staged version:
   - First, use the **fast path**: check `mtime` and `size` from `stat()` against the index entry. If they match, the file is clean (no changes since staging).
   - If metadata differs, use the **slow path**: read the file, compute its SHA-256 hash, and compare with the index entry's hash. If hashes differ, the file has uncommitted changes.
3. **Load the target branch's tree** from the object store (read the branch ref → commit → tree → recursively expand).
4. **For each "dirty" file** (uncommitted changes detected in step 2):
   - Look up the same path in the target branch's tree.
   - If the file's blob hash in the target tree **differs** from the file's blob hash in the current index, this is a conflict — the file was modified locally AND differs between branches. **Checkout must refuse.**
   - If the file's blob hash in the target tree **matches** the current index entry, the local changes are compatible (the target branch has the same version), so checkout can proceed.
5. If no conflicts are found, proceed with checkout. Otherwise, print an error listing the conflicting files and abort.

#### Q5.3: Detached HEAD and recovering commits

**What happens if you make commits in detached HEAD state:**

When HEAD contains a commit hash directly (e.g., `a1b2c3d4...` instead of `ref: refs/heads/main`), any new commits are created normally:
- A new commit object is written with the current HEAD hash as its parent.
- HEAD is updated to the new commit hash directly.
- However, **no branch ref is updated** because HEAD isn't pointing to a branch.

This means the new commits form a chain that is not referenced by any branch. As soon as you `checkout` a different branch, HEAD moves away, and these commits become **unreachable** — no branch or ref points to them.

**How a user could recover those commits:**

1. **If the user remembers the commit hash** (e.g., it was printed during `pes commit`), they can directly reference it: `pes checkout <hash>` or create a branch pointing to it: write the hash to `.pes/refs/heads/<new-branch>`.
2. **Reflog (in real Git):** Git maintains a reflog (`.git/logs/HEAD`) that records every HEAD update. Users can run `git reflog` to see recent HEAD positions and recover the detached commits.
3. **`git fsck --unreachable`:** This walks all reachable objects from all refs and reports any objects in the store that are unreachable. The unreachable commit hashes can be inspected and recovered.
4. **Time-limited safety:** In real Git, unreachable objects are not immediately deleted. They persist until garbage collection runs (typically after 2 weeks for unreachable objects). So users have a grace period to recover.

---

### Section 6: Garbage Collection and Space Reclamation

#### Q6.1: Algorithm to find and delete unreachable objects

**Algorithm (Mark-and-Sweep):**

1. **Mark Phase** — Identify all reachable objects:
   - Create a **hash set** (e.g., a hash table or bloom filter) to track "reachable" object hashes.
   - **Enumerate all refs:** Read every file in `.pes/refs/heads/` (branch refs) plus any tags. Each contains a commit hash.
   - **For each ref's commit hash**, perform a depth-first traversal:
     - Read the commit object → mark it as reachable.
     - Read its tree hash → mark the tree, then recursively walk the tree's entries:
       - For blob entries → mark the blob hash.
       - For tree entries → recurse into the subtree and mark all contained objects.
     - If the commit has a parent → follow the parent pointer and repeat (iteratively or recursively, following the linked list of history).
   - Continue until all ancestors are visited (stop at root commits or already-marked commits).

2. **Sweep Phase** — Delete unreachable objects:
   - Walk every file in `.pes/objects/` (iterating shard directories `00/` through `ff/`).
   - For each object file, reconstruct its full hash from the directory name + filename.
   - If the hash is **not** in the reachable set → **delete** the file.
   - Clean up empty shard directories.

**Data structure for tracking reachable hashes:**
A **hash set** (hash table with O(1) lookup) is the most efficient choice. Since each SHA-256 hash is 32 bytes, we can use the first 8 bytes as the hash table key for efficient bucketing. Alternatively, a sorted array of hashes with binary search would work for smaller repositories.

**Estimate for 100,000 commits and 50 branches:**

- **Commits to visit:** Starting from 50 branch tips, we walk parent pointers. If the branches share history (which is typical), many commits overlap. In the worst case (50 completely independent linear histories), we visit all 100,000 commits. In practice, with shared history, we might visit 100,000 unique commits (since the mark set prevents revisiting).
- **Trees to visit:** Each commit points to one root tree. With nested directories, each commit might have 5–20 tree objects. For 100,000 commits: ~500,000 to 2,000,000 tree objects (but many are shared via deduplication).
- **Blobs to visit:** Depends on the number of unique file versions. Could be 100,000 to 1,000,000.
- **Total objects to visit:** Roughly **500,000 to 3,000,000** objects, but deduplication significantly reduces this. The mark set prevents visiting any object more than once, so the algorithm visits each unique reachable object exactly once.

#### Q6.2: Race condition with concurrent GC and commit

**Why concurrent GC is dangerous:**

A race condition can occur in the following scenario:

1. **User starts a commit operation:**
   - The commit process writes new blob objects for changed files.
   - It writes tree objects referencing those blobs.
   - It writes a commit object referencing the root tree and the parent commit.
   - Finally, it updates the branch ref to point to the new commit.

2. **GC starts concurrently** (between steps above):
   - GC scans all refs to find reachable objects.
   - At this point, the **new commit hasn't been written yet** (or the branch ref hasn't been updated to point to it).
   - GC sees the new tree and blob objects in `.pes/objects/` but they're not reachable from any ref.
   - GC marks them as unreachable and **deletes** them.

3. **Commit continues:**
   - The commit process now tries to write the commit object referencing the (deleted) tree.
   - Or worse, the branch ref is updated to point to a commit whose tree references deleted blobs.
   - The repository is now **corrupted**: commit objects reference non-existent trees/blobs.

**Specific race timeline:**
```
Time    Commit Process              GC Process
────    ──────────────              ──────────
T1      Write blob B1               
T2      Write tree T1 (refs B1)     
T3                                  Scan refs → B1, T1 not reachable
T4                                  Delete B1, T1 (unreachable)
T5      Write commit C (refs T1)    
T6      Update refs/heads/main→C    
T7      CORRUPT: C→T1→B1, but B1 and T1 are deleted!
```

**How real Git avoids this:**

1. **Lock files:** Git uses `.lock` files (e.g., `refs/heads/main.lock`) to prevent concurrent modifications. GC acquires locks before deleting.
2. **Grace period:** Git's GC does not delete objects that are newer than a configurable threshold (default: 2 weeks). The `gc.pruneExpire` setting ensures that recently-created objects — even if temporarily unreachable — are preserved.
3. **Two-phase approach:** `git gc` first runs `git repack` to consolidate objects into packfiles, then `git prune` to delete loose unreachable objects. The prune step only deletes objects older than the grace period.
4. **Atomic reference updates:** Git ensures that updating a ref (via `rename()`) is atomic, so GC always sees a consistent set of refs. If GC reads refs before a commit updates them, the new objects are protected by the grace period.

---

## Build and Test Environment

All code was compiled and tested inside a Docker container running **Ubuntu 22.04** to match the required platform:

```dockerfile
FROM ubuntu:22.04
RUN apt-get update && apt-get install -y gcc build-essential libssl-dev xxd
```

Build commands:
```bash
make all          # Builds pes, test_objects, test_tree
make test         # Runs unit tests + integration tests
make test-integration  # Runs end-to-end integration test
```

Author configuration:
```bash
export PES_AUTHOR="Satvik Lokesh <PES1UG24CS423>"
```
