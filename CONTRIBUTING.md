# Contributing

## Workflow
1. Fork and create a feature branch.
2. Keep changes focused and small.
3. Run local checks before opening a PR.

## Local Checks
```powershell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

These commands use the same configure/build/test flow as CI and work with the
platform's default CMake generator. On Windows, use the `mingw` preset instead
if you specifically want to build with MinGW and have it installed.

## Pull Requests
- Fill out the PR template completely.
- Ensure CI passes.
- Request review from code owners.
- Squash commits when merging.

## Commit Messages
Use clear, imperative messages (e.g. "Add ...", "Fix ...").

## Reporting Issues
Use issue templates and include reproduction steps.

## Code of Conduct

Participation in this project is governed by our
[Code of Conduct](CODE_OF_CONDUCT.md).
