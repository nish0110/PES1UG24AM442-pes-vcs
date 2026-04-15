# Technical Overview: PES-VCS Architecture

## 1. Introduction
PES-VCS is a functional Version Control System (VCS) built from the ground up in C. It is designed to mimic the core architectural principles of Git, focusing on data integrity, content-addressable storage, and historical snapshots.

## 2. Core Concepts

### Content-Addressable Storage (CAS)
Unlike traditional systems that track changes based on filenames, PES-VCS identifies data by its content. Every file, directory, and commit is hashed using the **SHA-256 algorithm**. This means that if two files have the same content, they share the same unique ID, leading to automatic data de-duplication.

### The Object Store
All data is stored in the `.pes/objects` directory. To optimize filesystem performance, the system uses a **sharded directory structure**. The first two characters of a 64-character hash become a sub-directory name, and the remaining 62 characters become the filename.
* **Blobs**: Store raw file data.
* **Trees**: Represent directory structures, mapping filenames to hashes.
* **Commits**: Store snapshots including author info, timestamps, and pointers to parent commits.

## 3. The Lifecycle of a Change

### Staging (The Index)
The **Index** is a binary or text-based staging area that sits between the working directory and the permanent repository history. 
1. When a file is "added," the system hashes the file, creates a **Blob**, and updates the index with the file's metadata (permissions, size, and timestamp).
2. The index allows users to prepare exactly what will be included in the next snapshot without affecting the current branch history.

### Snapshotting (The Tree)
When a commit is initiated, the system recursively builds **Tree Objects**. These objects capture a "frozen" state of the project's folder hierarchy. Because trees are content-addressed, if a sub-directory hasn't changed between commits, the new tree simply points to the existing hash of the old sub-tree.

### Committing (The History)
A **Commit Object** is the final wrapper. It contains:
* The hash of the root Tree.
* The hash of the parent Commit (forming a linked-list structure).
* Metadata (Author name and Unix timestamp).
* A user-provided message.

## 4. Integrity and Atomicity
The system is designed to be crash-resistant. It utilizes **Atomic Writes** by writing updates to temporary files (e.g., `index.tmp`) and using the OS-level `rename()` syscall. This ensures that the repository metadata is never left in a partially written or corrupted state.

## 5. Technical Challenges
* **Pointer Management**: Traversing history requires following the "parent" pointers in commit objects back to the initial "root" commit.
* **Metadata Synchronization**: The system must efficiently detect "dirty" files in the working directory by comparing disk timestamps against the recorded values in the index.
