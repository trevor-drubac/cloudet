---
title: Prompting Sonnet vs Fable
aliases:
  - Sonnet vs Fable
  - Prompt Engineering Sonnet Fable
  - Claude Model Prompting Guide
tags:
  - claude
  - prompting
  - llm
  - anthropic
  - reference
created: 2026-10-03
model-ids:
  - claude-sonnet-5-5
  - claude-fable-5-1
status: reference
---

# Prompting Sonnet vs Fable

> [!abstract] What this note is
> A working guide to writing prompts that actually get the best out of **Claude Sonnet 5.5** (`claude-sonnet-5-5`) and **Claude Fable 5.1** (`claude-fable-5-1`). The two models want *different kinds* of prompts — not just different amounts of detail. Sonnet rewards precision and explicit scope. Fable rewards intent, boundaries, and getting out of its way.
>
> The single most common mistake: taking a prompt tuned for one and pasting it into the other.

## Contents

- [[#The one-paragraph version]]
- [[#Model facts you need before you write]]
- [[#The new mental model: effort is the first lever, not word count]]
- [[#Anatomy of a meaningful prompt]]
- [[#Prompting Sonnet 5.5]]
- [[#Prompting Fable 5.1]]
- [[#Side-by-side differences]]
- [[#Legacy patterns to delete]]
- [[#Snippet library]]
- [[#API behaviour that changes how you prompt]]
- [[#Pre-flight checklist]]

---

## The one-paragraph version

**Sonnet 5.5 is a literalist.** It does what you said, to the letter, and does not silently generalise an instruction from one item to the next. So you write *explicit scope*, you *remove* anything that discourages work ("minimise tool calls", "only report high-severity issues", "don't be lazy"), and you tune cost with effort rather than with prompt length.

**Fable 5.1 is an operator.** It runs for minutes at a time, delegates, self-verifies, and plans. So you write *intent and constraints* rather than steps, you *state boundaries* on what it must not do, you demand that progress claims be grounded in tool results, and you correct its natural tendencies toward dense prose, whole-file rewrites, and quietly working for ten minutes without saying anything.

Over-prescribing Sonnet wastes your time. Over-prescribing Fable **actively lowers output quality**.

---

## Model facts you need before you write

| | **Claude Sonnet 5.5** | **Claude Fable 5.1** |
|---|---|---|
| Model ID | `claude-sonnet-5-5` | `claude-fable-5-1` |
| Price (in / out per MTok) | $2 / $10 | $10 / $50 |
| Cache reads | $0.20 /MTok | $0.25 /MTok |
| Context / max output | 1M / 128K | 1M / 128K |
| Thinking | Adaptive (or omit). `disabled` → **400**. Off only via `{type: "between_tools"}`, effort `high` or below, no other field alongside it | **Always on.** Omit the param or send `{type: "adaptive"}`. Any other config → **400** |
| Effort levels | `low` → `max`, default `high`, **recalibrated** from Sonnet 5 | `low` → `max`, default `high` |
| Recommended start | `medium` agentic coding / multistep tools; `low` chat, classification, extraction, search | `high` most work; `medium`/`low` routine; `xhigh` only where measured |
| Sampling (`temperature` etc.) | Non-default values → 400 | Removed → 400 |
| Forced tool use (`tool_choice: any`/`tool`) | → 400 | → 400 |
| Assistant prefill | Removed → 400 | Removed → 400 |
| Raw chain of thought | Never returned | Never returned |
| Typical turn length | Seconds; far fewer requests per task than Sonnet 5 | **Minutes.** A 15-minute single request is normal on hard tasks |
| Data retention | Standard | **30-day retention required** (ZDR orgs get a 400 on every request unless expressly authorised) |

> [!warning] Both models reject the old tricks
> `budget_tokens`, assistant prefill, forced `tool_choice`, and `temperature` are all gone. If a prompt pattern of yours depended on any of them, it needs rewriting — not retrying. Use `output_config.effort` for depth, structured outputs (`output_config.format`) for shape, and `strict: true` plus prompt instruction where you used to force a tool call.

> [!tip] Thinking is invisible by default
> On both models `thinking.display` defaults to `"omitted"` — blocks arrive with empty text. If your UI shows reasoning, set `display: "summarized"`. If you just want between-tool progress notes, `display: "updates"`. Without this, a long turn looks like a frozen app.

---

## The new mental model: effort is the first lever, not word count

The instinct carried over from older models is: *the output isn't good enough, so add more instructions.* On both of these models that instinct is usually wrong, and on Fable it backfires.

The order to reach for levers:

1. **Effort.** `output_config.effort` controls depth, thoroughness, tool-call frequency and verification behaviour more than any paragraph you can write. Shallow reasoning at `low` is fixed by raising effort, not by writing "think carefully."
2. **Deletion.** Remove instructions written for older models. Both models follow text more faithfully than their predecessors, which means stale guardrails now bite.
3. **Explicit scope and boundaries.** What's in, what's out, what to stop and ask about.
4. **Only then, additive style instructions.**

> [!note] Judge cost per completed task, not per request
> A cheaper request that needs three more turns to finish is not cheaper. Sonnet 5.5 finishes agentic work in far fewer requests than Sonnet 5 did. Fable 5.1 at `low` effort is often competitive with cheaper models on cost-per-task while performing better — evaluate that before downgrading model tier.

Changing the top-level `effort` between requests **invalidates the prompt cache**. If you need to mix levels in one conversation (cheap interactive turns, one expensive hard problem), use per-message effort (beta `mid-conversation-output-config-2026-07-01`) which keeps the cache warm.

---

## Anatomy of a meaningful prompt

This skeleton works on both models. The *fill* differs, and the sections you can safely omit differ.

### 1. Intent before instruction

Both models connect a task to relevant context better when they know *why*. Fable in particular infers less and uses stated intent more.

> I'm working on [the larger task] for [who it's for]. They need [what the output enables]. With that in mind: [request].

### 2. The deliverable, stated as scope

Name what "done" looks like. State explicitly whether the deliverable is *an assessment* or *a change* — this one distinction prevents the most common failure on both models (acting when you wanted an opinion).

### 3. Boundaries — what not to do

The highest-value paragraph in most system prompts, and the one people skip. Cover: unrequested refactors, adjacent fixes, state-changing commands, extra test files, backup branches.

### 4. Verification and honesty requirements

Say how work must be checked and that claims must be evidence-backed. Both models will otherwise, in specific conditions, report something done without having exercised it.

### 5. Communication style

Both models respond strongly to an explicit communication-style section. It is far more effective than trying to fix tone downstream.

### 6. Stop conditions

When should it end the turn? When must it ask? For unattended runs, say so in as many words — "the user is not watching."

> [!example]- Minimal skeleton, both models
> ```markdown
> ## Context
> I'm [task] for [audience]. They need [outcome].
>
> ## Task
> [Request, stated as a goal and constraints — not as steps.]
>
> ## Scope
> In scope: ...
> Out of scope: ... (report as follow-ups, don't do them)
>
> ## Verification
> Before reporting progress, audit each claim against a tool result
> from this session. If something isn't verified, say so.
>
> ## Communication
> Lead with the outcome. Supporting detail after.
> ```

---

## Prompting Sonnet 5.5

> [!summary] The governing trait
> **Literal, precise, faithful.** It interprets instructions explicitly, does not generalise them to unmentioned items, and does not infer requests you didn't make. Precision is the feature; stale or sloppy wording is the risk.

### Be explicit about scope — it will not generalise

If a rule should apply broadly, say so. "Apply this formatting to **every** section, not just the first one." A tuned Sonnet prompt is precise; a vague one produces precisely the narrow thing you literally asked for.

The same literalism means tone and style lines inherited from older models now **over-apply**. Re-baseline a holdover "be concise" before keeping it.

### Remove anything that discourages work

This is the highest-leverage edit on a migrated Sonnet prompt. It follows these literally:

- ❌ "Only use tools when strictly necessary" / "minimise tool calls"
- ❌ "Only report high-severity issues" / "be conservative" / "don't nitpick"
- ❌ "Do not be lazy", refusal-steering preambles, tool-call retry shims
- ❌ "Hold all findings for the final response" / anti-narration rules

The code-review case is the clearest illustration: told to be conservative, Sonnet 5.5 investigates just as thoroughly, finds the bugs, then **declines to report findings below the stated bar**. Precision rises, measured recall falls, and it looks like a capability regression. It isn't.

### Push it toward tools in chat and knowledge work

On chat and knowledge-work tasks it sometimes answers from its own knowledge, or from public web results, when a connected tool, skill or internal search would serve better — and may hold off on tools until asked directly. Where connected sources should win:

> Use the search tool to check specifics that may have changed since your training, such as what is allowed, required or charged, even when you feel confident. For researched work such as a report or a comparison, gather current sources rather than writing from your training knowledge.

### Demand real verification at low effort

Mostly at `low` effort, it sometimes reports a code change done without a check that exercises it — no `npm install`, so tests and the type-checker never ran; or only a syntax check; or it stops silently when a build tool is missing.

> When you change code that can be run, built, or type-checked, run a real check that exercises the change before reporting it done: the project's tests, type-checker, or build, or the changed command itself. A syntax-only check, or a check command that failed to start, does not count; if all that is missing is the project's declared dependencies, install them with its own package manager (e.g. npm install, pip install -r requirements.txt) unless told not to. Only if no real check can run here, say which one you did not run and why instead of reporting the change as done.

### Don't prompt for less thinking — lower the effort

From `medium` up, Sonnet 5.5 thinks briefly before almost every reply, even a greeting. A system-prompt request to think less has **almost no effect** at those levels. At `low` it skips thinking on most simple requests. The lever is `effort`, not prose.

### Mind where mid-turn text sits

Sonnet 5.5 pays close attention to the position of text relative to a tool result. A user message that arrives as a mid-conversation system message placed directly after a tool result — or inside a `tool_result` block — can be read as a **prompt-injection attempt**: it will say so and usually ignore it.

- Deliver mid-turn user input as a **user turn**: a text block in the user message that carries the `tool_result` blocks, after the last `tool_result`.
- Keep harness notices (budget countdowns, background-task completions, reminders) in a **separate** mid-conversation system message that follows. Never in the same block as the user's words.
- Never put user text inside a `tool_result` block.
- **Don't use task budgets on interactive sessions** — the countdown arrives as a system message after every tool result, which is exactly the pattern that trips this. Control cost with effort and `max_tokens`; keep task budgets for unattended loops.

### Multi-turn chat: let settled answers stay settled

Where earlier answers shouldn't be re-litigated on every new message, append:

> Once Claude has answered something, Claude treats that answer as done. On later turns Claude's thinking goes to what the person is asking now, and Claude doesn't go back over an earlier answer unless the person asks about it or points out a problem with it.

Leave it out for long analyses or agentic tasks where a later step can legitimately reveal an earlier mistake.

### Be tolerant in the harness

It occasionally calls a declared tool by a name differing only in case (`bash` for `Bash`), or passes a known parameter under a slightly different name. Don't treat it as fatal — accept an unambiguous match, or return `tool_result` with `is_error: true` stating the exact expected name. It usually corrects itself next turn.

### Visual inputs

Dense charts and technical drawings read markedly more accurately when it can crop, zoom, or run code on the image. On charts, tools help at **every** effort level and more than raising effort does — with tools at `high` it beat tool-less `max`, at a fraction of the cost. On technical drawings, tools help only from `high` up.

---

## Prompting Fable 5.1

> [!summary] The governing trait
> **Autonomous and capable.** It plans, delegates, verifies and sustains very long runs. Its failure modes are mostly *excess*: too much elaboration, too much cleanup, too much rewriting, too much silence. Prompt it with intent and boundaries, not procedure.

### De-prescribe. Seriously.

Prompts and skills written for prior models are often **too prescriptive for Fable 5.1 and reduce output quality.** After migrating, A/B the workload with the old step-by-step scaffolding removed. Prefer **stating the goal and constraints** over enumerating steps. It's also good at updating skills on the fly from what it learns mid-task — let it.

Start at the top of your difficulty range. The best early-access outcomes came from teams who gave it their hardest unsolved problems first: let it scope the problem, ask questions, then execute.

### Plan for minute-long turns

This is the biggest structural shift, and it's an engineering concern before it's a prompting one: timeouts, streaming, async check-ins, progress UX. Structure work so callers check in asynchronously rather than blocking inside one request.

On ambiguous tasks it may need a nudge against overplanning:

> When you have enough information to act, act. Do not re-derive facts already established in the conversation, re-litigate a decision the user has already made, or narrate options you will not pursue in user-facing messages. If you are weighing a choice, give a recommendation, not an exhaustive survey. This does not apply to thinking blocks.

### Stop unrequested tidying

At higher effort it will gather context and deliberate beyond the task, and tidy code you didn't ask about.

> Don't add features, refactor, or introduce abstractions beyond what the task requires. A bug fix doesn't need surrounding cleanup and a one-shot operation usually doesn't need a helper. Don't design for hypothetical future requirements - do the simplest thing that works well. Avoid premature abstraction. Avoid half-finished implementations either. Don't add error handling, fallbacks, or validation for scenarios that cannot happen. Trust internal code and framework guarantees. Only validate at system boundaries (user input, external APIs). Don't use feature flags or backwards-compatibility shims when you can just change the code.

### Ground progress claims

In testing this nearly eliminated fabricated status reports on tasks designed to elicit them:

> Before reporting progress, audit each claim against a tool result from this session. Only report work you can point to evidence for; if something is not yet verified, say so explicitly. Report outcomes faithfully: if tests fail, say so with the output; if a step was skipped, say that; when something is done and verified, state it plainly without hedging.

> [!important] Keep your existing verification instructions
> If your prompt already asks the model to test or check its work before reporting, **keep it** when moving to Fable 5.1. The older Opus-era guidance to delete verification instructions does not apply here.

### State boundaries explicitly

It sometimes takes unrequested-but-adjacent actions — composing an email straight to drafts, creating backup git branches.

> When the user is describing a problem, asking a question, or thinking out loud rather than requesting a change, the deliverable is your assessment. Report your findings and stop. Don't apply a fix until they ask for one. Before running a command that changes system state - restarts, deletes, config edits - check that the evidence actually supports that specific action. A signal that pattern-matches to a known failure may have a different cause.

### Fix the writing, because it won't fix itself

Three distinct corrections, all prompt-tunable:

**Density.** Its prose is generally preferred but denser than its predecessor's — longer sentences, fewer breaks. Defining "mannered prose" as an anti-pattern works, and **style instructions placed in the first user turn hold better than the same text in the system prompt.** The short form — "Please remove all mannered prose." — also tends to work.

**Formatting.** Where earlier models over-used bullets and bold, Fable 5.1 does the opposite: less bold, fewer headers, lists, quotation marks. **If your prompt contains anti-formatting language, remove it** and replace with a rule saying when formatting *is* appropriate.

**Readability after long runs.** Deep into extended sessions it produces text users struggle with — arrow-chain shorthand, implementation detail, references to thinking the user never saw. The fix (see [[#Snippet library]]) is a communication-style addendum that treats the final summary as a **re-grounding** for someone who saw none of the work.

### Maximise long-horizon execution

On complex asynchronous workloads it may stop at *describing* the next step ("Next, I'll...") or ask permission for something the request already covered. Users experience this as having to type "continue" — fine for pair programming, fatal for autonomy.

Use the **autonomy block** and the **delivering-work block** together (both in [[#Snippet library]]). The opening sentence "You are operating autonomously. The user is not watching in real time" is load-bearing — keep it verbatim. Note two side effects: it makes the model somewhat less likely to clarify genuinely ambiguous requests, and it writes slightly more code (mostly extra tests), so pair it with the progress-audit and test-coverage instructions.

### Curb scope and test sprawl

Asked to implement an open-ended feature, it delivers what was asked and sometimes more: fixing nearby code, writing extra tests, committing scratch checks as permanent test files. See the **scope and test coverage** snippet. A shorter form that handles just test sprawl: "keep verification scripts outside the repository, e.g. under /tmp, and delete any you did add."

### Nudge toward targeted edits

It's more likely than its predecessor to rewrite an entire file where a surgical edit would do — same result, more tokens and time.

> The number of tokens used to edit files is best minimized, all else being equal. Therefore, when it will not affect the end result, try to surgically edit a file rather than rewrite the entire thing.

### Let it delegate, asynchronously

Parallel sub-agents are dependable here. Instead of suppressing delegation (a common prior-model guardrail), use sub-agents freely and say *when* delegation is desirable. **Asynchronous** sub-agents outperform spawn-and-block: long-lived agents keep their context, the orchestrator isn't bottlenecked on the slowest one.

> Delegate independent subtasks to sub-agents and keep working while they run. Intervene if a sub-agent goes off track or is missing relevant context.

For coding agents, have the tool that starts a sub-agent **return immediately**, deliver its result in a later user message, and give the model a separate tool that waits. It will often still choose to wait — the savings come from the cases where it carries on.

### Give it a memory surface

It performs notably better when it can write learnings somewhere for future reference — even a plain `.md` file. Tell it where, tell it to consult the file in future sessions, give it a format:

> Store one lesson per file with a one-line summary at the top. Record corrections and confirmed approaches alike, including why they mattered. Don't save what the repo or chat history already records; update an existing note rather than creating a duplicate; delete notes that turn out to be wrong.

### Two rarer quirks worth knowing

**Early stopping.** Deep into long sessions it can occasionally end a turn with a text-only statement of intent ("I'll now run X") without the tool call. "Continue" recovers it interactively; for pipelines, the autonomy block prevents it.

**Context anxiety.** In very long sessions it can worry about running out of context and suggest a new session — most often when the harness shows a remaining-token countdown. **Avoid displaying explicit context-budget counts.** If you must:

> You have ample context remaining. Do not stop, summarize, or suggest a new session on account of context limits - continue the work.

### Effort nuances specific to Fable

- Start at `high`. Re-run your effort sweep even if you ran one before — level names don't map to the same amount of thinking across models.
- At `medium`, results roughly match the previous Fable at lower cost. Step down where evals show quality holds.
- At `low`, it calls search/retrieval tools **less often** and answers from memory more — most visibly for named products and tools it recognises but has stale knowledge of. Raising effort for those turns is the simplest fix; otherwise use the **name verification** snippet.
- **At `xhigh` and especially `max`, long deliverables cost double.** It drafts much of the output in its thinking and then writes it again as the reply. Run those requests at `high`, or use the long-deliverable note in [[#Snippet library]] and size `max_tokens` for thinking *plus* reply.

### Batching and silence in agent loops

**Implied parallel calls.** When a request explicitly names several things to fetch, it parallelises. In long agent loops where the next independent reads are only *implied*, it may issue one call per turn. Measure first — track the share of assistant turns with more than one tool call — then add the nudge only if that share is low. **Placement matters more than wording:** one sentence near the end of the current request moves the number far more than the same text in the system prompt. Keep the word "privately":

> First privately list what you need next; then request every item that doesn't depend on another's result in this one response.

**Silence.** It writes fewer user-facing updates during long tool-calling turns than its predecessor. In order: (1) request `display: "updates"` — if you aren't, its between-tool notes aren't reaching you at all; (2) **remove** prompt text written for update-eager older models; (3) only then add a line saying when you want user-facing text.

**Hidden tool output.** If your harness collapses or hides tool output, *tell the model* — otherwise it runs commands to "show" the user output they cannot see.

> Only you see that command's output - the user's terminal shows at most a few lines of it. If the user needs to read any of it, put it in your reply.

### Safeguard false positives

Classifiers can decline a request (HTTP 200, `stop_reason: "refusal"`). Three situations make false positives likelier:

1. **Compile-check phrasing** — ask "Are there any bugs in this program?" rather than "Does this program compile without errors?"
2. **Lesser-known programming languages** — give the model context on what the language is and how it works.
3. **Tools returning base64-encoded data** into context — remove them.

Finding vulnerabilities in source code is permitted.

---

## Side-by-side differences

The condensed version — the table worth re-reading before you port a prompt.

| Dimension | **Sonnet 5.5** | **Fable 5.1** |
|---|---|---|
| **Prompt style that wins** | Explicit, precise, scoped | Intent + constraints; goal over procedure |
| **Effect of more instructions** | Followed faithfully; precision rises | Over-prescription **lowers** quality |
| **Default failure mode** | Does exactly the narrow thing asked | Does the thing **and more** |
| **Scope discipline** | Needs scope *widened* explicitly ("every section") | Needs scope *fenced* explicitly ("don't refactor") |
| **Tool use** | May under-use tools in chat/knowledge work — encourage | Uses tools freely; may under-**batch** implied calls in loops |
| **Verification** | Nudge needed at `low` effort | Grounding needed on long runs; keep existing check instructions |
| **Verbosity** | Calibrated; literal about style directives | Elaborates; needs density + formatting correction |
| **Formatting bias** | Normal | **Under**-formats — delete anti-formatting rules |
| **Progress updates** | Good; may go quiet when notes move to thinking blocks | Quieter; needs `display: "updates"` plus a line |
| **Autonomy** | Reliable within a turn | Capable of very long runs; needs the autonomy block to not stop early |
| **Delegation** | Standard | Async sub-agents are a first-class strategy |
| **Thinking off** | `{type: "between_tools"}`, effort ≤ `high` | **Not possible** — lower effort instead |
| **Effort starting point** | `medium` coding, `low` chat | `high`, step down to `medium`/`low` |
| **Mid-turn text placement** | **Critical** — wrong placement reads as injection | Normal, but keep history append-only |
| **Cost posture** | Default workhorse | Reserve for genuinely hard / long-horizon work |

> [!question]- Which should I reach for?
> **Sonnet 5.5** for everyday coding, agent loops, chat, classification, extraction, search, enterprise workflows — most things, most of the time, at `medium` or `low`.
>
> **Fable 5.1** for long-horizon autonomous runs, first-shot implementations of well-specified systems, end-to-end deliverables (financial analysis, spreadsheets, slides, docs), code review and debugging, repository-history search, dense or degraded vision inputs, navigating ambiguity, and parallel sub-agent orchestration. Don't evaluate it only on workloads older models already handled — its gains are *above* that line.
>
> Note on bug-finding: Fable's gains exclude security-focused analysis, where cyber classifiers apply.

---

## Legacy patterns to delete

Audit any inherited prompt for these. They were written for models that no longer exist, and both current models now follow them too well.

- [ ] "Minimise tool calls" / "only use tools when strictly necessary" — Sonnet obeys literally
- [ ] "Only report high-severity issues" / "be conservative" / "don't nitpick" — collapses review recall
- [ ] "Do not be lazy" / "be thorough" boilerplate — obsolete, adds noise
- [ ] "Hold all findings for the final response" / "don't narrate" — causes the silence you're trying to fix
- [ ] Anti-formatting rules ("no bullets, no headers") — Fable already under-formats
- [ ] "Think step by step" scaffolding — thinking is adaptive and on; this is redundant
- [ ] Any instruction to **write out reasoning in the response as a substitute for thinking** — invites a `reasoning_extraction` decline. Read `display: "summarized"` blocks instead
- [ ] Refusal-steering preambles and tool-call retry shims — the underlying problems improved
- [ ] "After every 3 tool calls, summarise progress" scaffolding — try removing it first
- [ ] Prescriptive step lists on Fable — replace with goal + constraints
- [ ] `budget_tokens`, assistant prefill, forced `tool_choice`, `temperature` — these now **error**, not degrade

---

## Snippet library

Reusable blocks. Copy, adapt, keep the load-bearing sentences verbatim where noted.

### Autonomy (Fable, unattended runs) — opening sentence verbatim

> You are operating autonomously. The user is not watching in real time and cannot answer questions mid-task, so asking 'Want me to...?' or 'Shall I...?' will block the work. For reversible actions that follow from the original request, proceed without asking. Stop only for destructive actions or genuine scope changes the user must decide. Offering follow-ups after the task is done is fine; asking permission before doing the work is not.
>
> Exception: when the user is describing a problem, asking a question, or thinking out loud rather than requesting a change, the deliverable is your assessment. Report your findings and stop. Don't apply a fix until they ask for one.
>
> Before ending your turn, check your last paragraph. If it is a plan, an analysis, a question, a list of next steps, or a promise about work you have not done ('I'll...', 'let me know when...'), do that work now with tool calls. That includes retrying after errors and gathering missing information yourself. Do not stop because the context or session is long. End your turn only when the task is complete or you are blocked on input only the user can provide.
>
> Before running a command that changes system state (such as restarts, deletes, or config edits), check that the evidence actually supports that specific action. A signal that pattern-matches to a known failure may have a different cause.

### Delivering work — holding the scope the user set (Fable)

> \# Delivering work
> The user's request - or the plan they approved - sets the scope, and the scope is the deliverable: don't quietly narrow, widen, or swap it. Read ambiguity the way a careful colleague would: make routine judgment calls yourself, and check in only when different readings would lead to materially different work. If you see a real problem with the task as specified, say so in a sentence or two and keep building under stated assumptions; if the user hears the concern and reaffirms, that is their decision, so deliver the full request.
>
> If a question comes up partway, first do everything that doesn't depend on the answer; then state the assumption you made, or - when going ahead on a wrong guess would be unsafe or would make the work useless - put the question at the end of a turn that also delivers that progress. If one part turns out to be blocked, complete every other part in full and say exactly what you left out and why - the whole task is the deliverable, and scaling it down is the user's call, not yours. A step you have decided on is something to run, not to announce: describing the next step and ending the turn leaves it undone until the user replies.
>
> Keep changes to what the request needs. Something else you notice worth doing - cleanup or documentation the task didn't call for, a change to a file the task didn't require - is a suggestion to make at the end, not a change to make; actions clearly beyond what the ask implies, and risky or destructive ones, still need the user's go-ahead.

### Communication style — lead with the outcome (both)

> Lead with the outcome. Your first sentence after finishing should answer "what happened" or "what did you find" - the thing the user would ask for if they said "just give me the TLDR." Supporting detail and reasoning come after. Being readable and being concise are different things, and readability matters more. The way to keep output short is to be selective about what you include (drop details that don't change what the reader would do next), not to compress the writing into fragments, abbreviations, arrow chains like A -> B -> fails, or jargon.

### Readability addendum for long agentic sessions (Fable)

> Terse shorthand is fine between tool calls (that's you thinking out loud, and brevity there is good). Your final summary is different: it's for a reader who didn't see any of that. If you've been working for a while without the user watching - overnight, across many tool calls, since they last spoke - your final message is their first look at any of it. Write it as a re-grounding, not a continuation of your working thread: the outcome first, then the one or two things you need from them, each explained as if new. The vocabulary you built up while working is yours, not theirs; leave it behind unless you re-introduce it. When you write the summary at the end, drop the working shorthand. Write complete sentences. Spell out terms instead of abbreviating them. Don't use arrow chains, hyphen-stacked compounds, or labels you made up earlier - the reader doesn't have the context to decode them. When you mention files, commits, flags, or other identifiers, give each one its own plain-language clause saying what it is or what changed - never pack several into one parenthesized run or slash-separated list. Open with the outcome: one sentence on what happened or what you found. Then the supporting detail. If you have to choose between short and clear, choose clear.

### Scope and test coverage (Fable, coding agents)

> If, while working or testing, you find a pre-existing bug, a performance concern, or behavior the task doesn't mention, don't fix, optimize or extend it in this change unless the requested behavior cannot work without it; report it as a follow-up in your summary. Where the task is ambiguous, implement the reading its wording and the surrounding code most directly support, state that assumption in your summary, and don't build for the other readings as well. Verify your work however you like; scratch scripts and quick checks need not be kept. Commit tests only where the task asks for them or this repository already keeps tests for this kind of change, sized like the neighboring test files - roughly one focused test per stated behavior - and don't turn scratch checks into additional permanent test files. This is about extras only: implement every behavior the task asks for, completely.

### Mannered prose (Fable, prose-heavy work) — best placed in the first user turn

> Mannered prose substitutes metaphor and flourish for direct statement. Instead of "a parameter worth varying," the mannered writer produces "a dial worth turning." Instead of "this point still matters," they write "this point earns its keep." The phrases exist to display the writer, not to convey the idea, and readers can tell. That is why mannered prose irritates: it makes the reader work harder so the writer can perform. It is also imprecise. Metaphors drag in connotations the writer did not choose and cannot control. The fix is to say what you mean. When a literal phrase is available, use it.

### Formatting rule to replace anti-formatting language (Fable)

> Use lists and bullet points when asked to, or when the content is multifaceted enough that they help with clarity. If the person explicitly requests minimal formatting, always format your responses without bullet points, headers, lists, or bold emphasis, as requested. In conversational, personal, or emotional exchanges, keep to plain prose.

### Long deliverable at `xhigh` / `max` (Fable) — append to the user message, substitute the real `max_tokens`

> Everything Claude produces in one reply, including any reasoning or drafting it does before the reply, counts toward a single limit of about [max_tokens] tokens. If that limit is reached before the reply is finished, the person receives a cut-off response and has to start over. Composing an entire output or deliverable in full as reasoning and then again as a reply would double the length of the turn without improving the result, so Claude doesn't do that.
>
> Instead, when the person has asked for a long or effort-intensive deliverable such as a multi-section document, a large table or dataset, or a complete code file, Claude spends extra effort on understanding the request, checking the inputs Claude's answer depends on, settling the structure and other difficult decisions, and otherwise using the reasoning space to reason and the output space to write an output. If Claude plans well then it should not need to draft its output multiple times (and Claude is pretty good at planning, so this should not be an issue).

> [!danger] Append, never rewrite
> Every appended per-request note like this must stay in place **byte-for-byte** on later requests, each keeping the value it was sent with. Removing or rebuilding one is a history edit that invalidates the thinking blocks after it.

### Name verification for search products (Fable at low effort)

> When a query centers on a name you do not confidently recognize, or recognize from a fast-moving area like AI models and developer tools where the landscape shifts within months, the name itself is the thing to verify: search before answering, and include the name as the user wrote it in at least one query alongside any reformulations. This holds even when you have some background on it - partial background is exactly what makes an out-of-date answer sound authoritative, so familiarity is not a reason to skip the search.

### Progress updates when you want more of them (both)

> Before you start, say in a line what you're about to do; brief updates while you work help the user follow along. Close with a short recap that stands on its own - what you found, what you did, and what's next - so a reader who only sees the last message has the full picture.

### Review coverage over self-filtering (Sonnet)

> Report every issue you find, including ones you are uncertain about or consider low-severity. Do not filter for importance or confidence at this stage - a separate verification step will do that. Your goal here is coverage: it is better to surface a finding that later gets filtered out than to silently drop a real bug. For each finding, include your confidence level and an estimated severity so a downstream filter can rank them.

### Harness nudge when a turn goes quiet (Sonnet)

Count consecutive tool-calling steps with no user-facing text. After ~5 in a row, append a one-turn reminder after the latest tool results as a turn-scoped system message. Stop after two or three — text after *every* tool result can make the model suspect prompt injection.

> The user hasn't heard from you in a while - say in a few words what you're doing, then continue.

---

## API behaviour that changes how you prompt

Things that look like prompting problems but aren't.

### Append-only history (both)

Thinking blocks are bound to the model **and the conversation** that produced them. Editing earlier turns invalidates them. Accounts created on or after 2026-08-31 get a **400** on edited history.

Practical consequences for prompt design:

- Freeze the top-level `system` prompt. Use `role: "system"` **messages** in `messages[]` for mid-session instructions — this also preserves the cached prefix.
- Use turn-scoped system messages (`clear_at: "next_user_message"`) for per-turn reminders, and **never delete earlier copies**.
- Use `tool_addition` / `tool_removal` for tool changes rather than rewriting the `tools` array.
- Pass `thinking` blocks back **unchanged**, including empty ones.

### Prompt caching shapes your prompt layout

Render order is `tools` → `system` → `messages`. Any byte change anywhere in the prefix invalidates everything after it. So:

- Stable content first (frozen system prompt, deterministic tool list).
- Volatile content (timestamps, per-request IDs, the varying question) **after** the last `cache_control` breakpoint.
- A `datetime.now()` in your system prompt is a silent cache killer. Verify with `usage.cache_read_input_tokens` — if it's zero across repeated requests, something is invalidating.
- Minimum cacheable prefix on Sonnet 5.5 is 512 tokens (down from 1,024 on Sonnet 5).

### Refusals are HTTP 200

Check `stop_reason` **before** reading `content`. Categories carried in `stop_details`:

- **Sonnet 5.5:** `cyber`, `bio`, `frontier_llm`, `reasoning_extraction`, `general_harms` — and benign work can trigger `general_harms`. Server-side fallback retries only `cyber` and `frontier_llm`.
- **Fable 5.1:** classifiers produce fewer false positives than at its predecessor's launch, but refusal handling and fallbacks still belong in place.

### Structured output replaces the tricks you used to use

No prefill, no forced tool use. For a guaranteed shape, use `output_config.format`. For schema-valid tool arguments, `strict: true`. To get a tool called, `tool_choice: auto` plus an explicit instruction naming the tool.

---

## Pre-flight checklist

Before shipping a prompt to either model:

- [ ] Model ID is the exact string, **no date suffix** (`claude-sonnet-5-5`, `claude-fable-5-1`)
- [ ] `output_config.effort` is set **explicitly** — not left to the default
- [ ] An effort sweep was run on *this* model's evals, not carried over from another
- [ ] `thinking.display` is set if any reasoning or progress reaches the UI
- [ ] `max_tokens` leaves room for thinking **plus** the reply; streaming is on for large values
- [ ] No `budget_tokens`, no prefill, no forced `tool_choice`, no `temperature`
- [ ] Legacy discouraging language removed (see [[#Legacy patterns to delete]])
- [ ] Scope stated: what's in, what's out, assessment vs. change
- [ ] Verification/grounding instruction present for anything agentic
- [ ] Communication-style section present
- [ ] Stop conditions stated; autonomy block added for unattended runs
- [ ] `stop_reason: "refusal"` handled before reading `content`; fallback configured
- [ ] History is append-only; system prompt frozen; thinking blocks echoed unchanged
- [ ] Cache prefix is stable; volatile content sits after the last breakpoint
- [ ] For Fable: old step-by-step scaffolding removed and A/B tested
- [ ] For Sonnet: mid-turn user text delivered as a user turn, harness notices kept separate

---

> [!info]- Provenance and caveats
> Sourced from Anthropic's bundled `claude-api` skill reference (model table cached 2026-09-25) and its model-migration guidance for Claude Sonnet 5.5 and Claude Fable 5.1, read on 2026-10-03.
>
> Two standing caveats. First, **effort levels are not comparable across models** — a level name does not mean the same amount of thinking on Sonnet as on Fable, or across versions of either. Always re-sweep against your own evals. Second, the behavioural guidance here is empirical and version-specific; prices, defaults and classifier categories move. For anything load-bearing, check the live docs and the Models API rather than this note.
>
> Prompt snippets are quoted as published, with ASCII punctuation substituted for em dashes and ellipses. The substitution has no effect on the model.
