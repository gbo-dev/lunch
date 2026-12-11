# Project instructions

- When the documentation and existing code conflict, follow the code's conventions, and in your final reply, list all the inconsistencies you found.
- Document only context that would be durable over time: setup, workflows, and architectural decisions. Avoid transient details, revision diaries, and unverified claims.
- The README sells the value in short tables; longer explanations go in `docs/` and are linked from it.
- Ask the user when a brief answer or simple action on their part would avoid medium to substantial investigation or a complicated workaround.
- Write first, check once: complete the whole code change first then if needed run tests, checks, lint, and validate at the end.
- Prototype first: add long-lived tests once behavior settles.
- Write tests to catch realistic regressions in durable behavior, not to maximize test count or coverage. Test through what a user or caller relies on (commands, public APIs, saved data, error handling), so a test fails when that behavior breaks and keeps passing through a refactor that preserves it. Do not pin private helpers, internal call order, or exact wording nobody depends on.
- Until version 1.0 backwards compatibility is not needed; Warn before performing destructive changes.
- Do not use em dashes.
- Prefer fewer dependencies. Cost of maintaining a fork can sometimes be worth it.
- Use a `justfile` for project workflows. Its default recipe runs `just --list`.

# Git

- Use scoped commit titles: `<scope>: <description>`. Follow the `scoped-commits` skill.
- Prefer fewer, larger commits that each tell a coherent story. Make a new commit only for a change that stands on its own.
- Amend local commits before creating new commits if the changes are related.
- Do not add `Co-Authored-By` trailers that name an AI model to commit messages.
- Keep history linear: rebase branches onto main and fast-forward main. Avoid merge and revert commits.
- Do not open pull requests: we can rebase and fast-forward locally instead.
- Worktrees are created upon user request, not by default.

# UI

- Avoid extraneous cognitive load. Show text, controls, and intermediate states only when they help users understand what matters, make a decision, or take an action.

# Validation

- Do not use browser automation or capture screenshots unless explicitly requested by the user.
- By default, focus on implementing the requested change and hand visual validation over to the user.
