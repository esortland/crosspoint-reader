# Next Wave Reader Roadmap Plan

Created: 2026-04-02
Slug: `next-wave-reader-roadmap`

## Milestones

### Milestone 1

- Goal:
  - Land the shared storage and I/O foundation changes first: debounced settings/credential persistence, direct TOC parsing, and direct cover/thumb decoding without temporary EPUB staging files.
- Acceptance criteria:
  - Settings and Wi-Fi credential writes are coalesced or guarded against redundant flash writes.
  - EPUB TOC parsing no longer requires `toc.ncx` or `toc.nav` temp files.
  - EPUB cover and thumbnail generation no longer depend on `.cover.jpg` or `.cover.png` temp staging, or any remaining staging is explicitly justified and isolated.
  - Resource-risk notes cover cache invalidation, heap allocation, and cold-open behavior.
- Validation commands:
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run`
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio check --fail-on-defect low --fail-on-defect medium --fail-on-defect high`
  - Task-specific cold-cache timing or smoke commands to be added in `documentation.md`

### Milestone 2

- Goal:
  - Add a per-book state layer that future reader features can share safely.
- Acceptance criteria:
  - A per-book sidecar format and location are defined for bookmark data and profile overrides.
  - The persistence model is versioned or otherwise invalidation-safe.
  - Writes for the new sidecar data are atomic and throttled appropriately for flash/media health.
  - Architecture notes explain precedence between global settings and per-book overrides.
- Validation commands:
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run`
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio check --fail-on-defect low --fail-on-defect medium --fail-on-defect high`
  - Serialization or sidecar smoke tests to be added in `documentation.md`

### Milestone 3

- Goal:
  - Deliver reader state features with the new sidecar layer: bookmarks and per-book reading profiles.
- Acceptance criteria:
  - EPUB and TXT can create, list, and jump to bookmarks.
  - Per-book profiles can override selected reading settings without mutating the global defaults unintentionally.
  - Reader UI remains orientation-safe and logical button behavior is unchanged.
  - Resume/progress behavior remains correct after bookmark and profile changes.
- Validation commands:
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run`
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio check --fail-on-defect low --fail-on-defect medium --fail-on-defect high`
  - Milestone-specific smoke or unit checks to be added in `documentation.md`

### Milestone 4

- Goal:
  - Deliver reader feedback upgrades: ETA in chapter/book surfaces.
- Acceptance criteria:
  - ETA is exposed in a user-visible surface such as the status bar or reader menu and is based on real rolling page-turn timing.
  - Heap/stack risks for the added reader-state and ETA work are documented where needed.
- Validation commands:
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run`
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio check --fail-on-defect low --fail-on-defect medium --fail-on-defect high`
  - ETA smoke checks to be added in `documentation.md`

### Milestone 5

- Goal:
  - Improve acquisition and collection UX with safer OPDS downloads and a metadata-backed library surface.
- Acceptance criteria:
  - OPDS download flow handles filename collisions and partial-download cleanup safely.
  - OPDS download UX adds at least one of cancel, destination policy, or open-after-download behavior.
  - A library-oriented browsing surface uses metadata rather than raw directory filenames as the primary experience.
  - The library surface does not introduce blocking metadata work on each render pass.
- Validation commands:
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run`
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio check --fail-on-defect low --fail-on-defect medium --fail-on-defect high`
  - OPDS and library smoke checks to be added in `documentation.md`

### Milestone 6

- Goal:
  - Finish the lower-level performance polish: XTC grayscale render optimization, hot utility callback cleanup, and targeted benchmarks.
- Acceptance criteria:
  - XTC 2-bit rendering reduces repeated decode work or otherwise cuts CPU time with a documented memory budget.
  - `std::function` is removed from hot utility paths where the benefit is real and measurable.
  - Benchmarks or timing logs are added for the changed hot paths.
  - Final integration notes capture any remaining hardware-only verification.
- Validation commands:
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run`
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio check --fail-on-defect low --fail-on-defect medium --fail-on-defect high`
  - XTC or callback microbenchmark commands to be added in `documentation.md`

## Decision Notes

- Record scope or architecture changes here.
  - This roadmap assumes `.codex/tasks/ux-perf-pack/` is the completed baseline.
  - Shared storage and cache work is first because later reader and library features depend on those paths and would be harder to untangle after new state files exist.
  - Per-book state is split out before bookmarks/profiles so serialization and precedence decisions happen once.
  - Library and OPDS work comes after the I/O foundation so metadata and cover-heavy flows benefit from the lower-latency paths.
  - XTC optimization and callback cleanup are last because they are lower-product-leverage than reader UX features and more isolated.
  - Implementation diverged from the initial architecture note by storing bookmarks and per-book profiles in `/.crosspoint/reader_state/` instead of inside EPUB/TXT cache folders, because cache deletion should not wipe reader state.
  - The library milestone was satisfied with a metadata-backed surface built on the expanded `RecentBooksStore` rather than a full recursive SD metadata index, to keep RAM and blocking I/O risk bounded in this pass.
  - In-book search was removed after implementation at user request, so Milestone 4 now covers ETA only.
  - A follow-up wave was added after device feedback and is now implemented locally on top of the baseline roadmap in this order:
    1. File-browser delete affordance and TXT page-buffer reuse.
    2. EPUB reading-stats cache/estimation so stats no longer trigger missing-section builds.
    3. Per-book profile editor shared by EPUB and TXT.
    4. Home recent-cover generation moved out of the render path.
    5. OPDS worker-driven fetch/download plus cancel support.
    6. Full-library index backed by recursive SD-card scanning rather than recents only.

## Architecture Notes

- Capture intended structure before implementation drifts.
  - Use `/.crosspoint/reader_state/` for bookmarks and per-book profiles so the data survives layout cache invalidation and delete-cache actions.
  - Keep bookmark/profile persistence decoupled from core layout caches so cache invalidation does not wipe user state.
  - Avoid destructive download behavior: prefer temp destination plus verified rename over removing the final file up front.
  - For XTC optimization, prefer row- or byte-level decode reuse with explicit memory accounting before adding buffers.
