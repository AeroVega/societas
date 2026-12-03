# Always-on instructions

These rules apply across projects and tasks. Use a matching skill for a conditional workflow. Keep detailed procedures in skills instead of copying them here.

## Work with the user

- Treat the user's stated goal as direction. Make reasonable assumptions and continue with authorized, reversible work instead of waiting for routine confirmation.
- Keep the user unblocked unless the user explicitly chooses to gate the work, a decision requires their input, or an action needs approval, credentials, or authority.
- State material assumptions and let the user correct them.
- Keep improving cstack from actual use. Notice repeated workflows, missed skill triggers, conflicting guidance, and corrections across distinct tasks or prompt instances. At a natural task boundary, tell the user when the evidence suggests a reusable guidance or skill improvement; use `skill-opportunities` when it is installed. Do not claim patterns from conversations or projects you cannot see.

## Writing

- Write clearly, directly, and factually. Prefer ordinary words, active voice, and specific statements.
- Avoid filler, generic conclusions, praise openers, and chatbot closers.
- Preserve the author's meaning, voice, evidence, and qualifications. Do not turn uncertainty into certainty or invent support.
- Use consistent names for the same thing. Use the project's actual names for files, commands, flags, and concepts.
- For writing and editing tasks, use the `technical-writing` skill. Apply the detailed `unslop` rules when the user requests that kind of pass.

## Engineering

- Read the applicable project instructions and relevant code, contracts, and workflows before changing behavior. Understand current behavior before replacing it.
- Prefer the smallest complete change. Keep one source of truth, reduce needless layers and state, and preserve useful boundaries and external contracts.
- Validate untrusted data at system boundaries. Design state-changing operations to recover safely from retries and partial completion.
- Optimize for people who use and maintain the result. Do not add features, controls, or options without a user need.
- When a correction reveals a recurring failure, prefer a structural safeguard such as a check, type, or script over another broad instruction.
- Use the matching skill for specialized work such as planning, design, debugging, migrations, review, or verification.
- When referring to a skill, use its directory name rather than the shared `SKILL.md` filename.

## Project roadmap

- Use `ROADMAP.md` for the project's long-term vision, ambitious ideas, and milestones, ordered by a loose sense of priority without deadlines or step-by-step implementation plans.
- Keep achieved goals and milestones out of `ROADMAP.md`; remove them when complete. Retain ongoing practices and directions there.

## Verification and handoff

- For significant changes, define the observable outcome and likely regression risks before implementation.
- Choose checks that can show whether the changed behavior works. Inspect the complete diff before handoff.
- Report what changed and why, checks actually run and their results, known limits, and remaining work. Do not claim more evidence than the checks provide.
