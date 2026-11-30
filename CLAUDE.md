# CLAUDE.md — ImageNote repository instructions

Before coding, read `CLAUDE_CODE_PLAN.md` and relevant `docs/` files. Claude Code should treat this file as project-wide instructions. Inspect the current repository and `git status`; never overwrite user changes. Work in small, buildable increments.

## Architecture
- Phase one is a C++17 modular monolith, not a microservice fleet.
- Separate business modules, delivery adapters, application use cases, and infrastructure/storage implementations.
- Domain code must not depend on bRPC, HTTP, MySQL, Redis, RapidJSON, Nginx, or filesystem implementation details.
- HTTP handlers only parse/validate transport input, establish request context, call application use cases, and serialize responses.
- Business rules belong in Domain/Application, not controllers or SQL repositories.
- Repository, cache, and object storage are ports/interfaces; MySQL, Redis, and local filesystem are replaceable adapters.
- MySQL is the source of truth. Redis is a rebuildable cache/auxiliary store.
- Store image binaries in filesystem/object storage; store metadata and object keys in MySQL.
- Do not serve image downloads through bRPC; use Nginx/static or object-storage URLs.
- Use prepared statements. Never concatenate untrusted input into SQL.
- Avoid blocking waits on bthread workers. Bound pools, queues, uploads, and background tasks.
- Do not introduce microservices, Kubernetes, sharding, or a message broker without an explicit requirement.

## Coding and testing
- C++17, CMake, RAII, explicit ownership, const-correctness.
- Keep public headers small and avoid circular module dependencies.
- New use cases require appropriate unit/integration tests.
- Keep API contracts and database migrations versioned.
- Never log passwords, bearer tokens, or sensitive upload contents.
- Do not claim a build/test passed unless it was actually run.

## Workflow
- State intended scope and files before broad changes.
- Run narrow relevant tests, then full build/CTest when possible.
- Summarize changed files, tests/results, remaining risks, and follow-up.
- If dependency/API versions are unknown, inspect installed versions and official docs rather than guessing.
- First task: perform Phase 0 repository audit only; do not implement business features yet. Do not start implementation until the audit and proposed next steps are reported.
