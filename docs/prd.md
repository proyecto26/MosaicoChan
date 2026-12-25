# MosaicoChan PRD: a sales content robot for small sellers

Last updated: 2026-12-25. Tracking issue: #21. Seller outcome: #39.

MosaicoChan is a desk robot on the ESP-Mosaico that helps a small seller attract customers and sell products through useful social content, with less marketing work and no phone app. v1 demonstrates one seller using it from product selection to approved, export-ready content for the Bilibili AI Creation Contest S2.

## 1. Executive summary

**Problem.** A small seller needs to bring customers to their products repeatedly, but has limited time or skills to plan, film, edit and prepare content. Generic AI generation can leave the seller with inaccurate products, captions to fix or clips that are not useful for a sale.

**Solution.** MosaicoChan sits on the counter or desk, helps the seller choose what to promote and a clear product message, co-hosts filming, and accepts photos and a reference video by QR for Remake (original seller footage is the input for Produce). It prepares a clip using the seller's product facts and local GPU workflow, with human approval before gated actions. The seller reviews the result and controls any publication. The goal is content the seller would actually use to attract buyer interest, not a guarantee of sales.

**Success criteria for v1 (the hackathon build)**

| # | KPI | Target | How it is measured |
| --- | --- | --- | --- |
| 1 | Contest entry | One original landscape Bilibili video of at least 60 s, with one consenting seller using the robot from wake to approved export | Uploaded with the official title marker, topic and required tags before the announced deadline (TBD) |
| 2 | Robot feels alive | Reflex reaction to a pat, wave or NFC tap in under 100 ms; first spoken word within 1.5 s p50 and 2.5 s p90 after the person stops talking | Session log timestamps over 50 turns |
| 3 | Brain drives the body | At least 95% of replies produce a valid robot tool call (head, face, LED) | Tool-call eval, 100 recorded utterances |
| 4 | Remake turnaround | A 30 s reference video plus 3 to 10 photos becomes an approved 9:16 clip in under 30 minutes | Workflow history on the RTX 5090 |
| 5 | No unapproved output | 0 renders without the rights pat and 0 posts without the human confirm | Audit of the durable workflow history |

### Seller outcome and evidence

The commercial outcome is to help a seller attract qualified buyers and sell more, while spending fewer active minutes on each repeatable launch. The contest build can demonstrate that it prepares something useful; one demo cannot establish a sales lift. Keep these observations separate from the engineering KPIs.

| Signal | v1 evidence | Follow-up commercial evidence |
| --- | --- | --- |
| Seller effort | Active seller minutes, elapsed time and corrections against a comparable ordinary workflow | Repeat across launches; measure time saved and operating cost |
| Product accuracy | Confirm exact product, offer, price, currency and destination; check decisive visual features throughout the approved clip (#40) | Track rejected or corrected variants and return to seller review if unclear |
| Sales readiness | Seller says whether they would publish the asset, with a clear product message and a correct next step | With consent, use comparable windows to record impressions, qualified clicks/inquiries and confirmed orders where available (#41) |
| Repeat use | Seller completes one product task and approves or declines a preview | Ask if the seller would pay for another batch; record repeat use and paid repeat only if observed |

Before the video shoot, compare two original, similar-looking fictional product variants with the same inputs and a stated revision budget. Include a wrong-variant mid-clip and an unreadable-label negative control. Do not pass either as verified. A real seller can perform the same private rehearsal with consent; capture time and approval, not a claim of increased sales. A verified product record may be selected manually if NFC is unavailable on the bench rig.

The product workflow and contest submission are separate deliverables: the merchant's sales-ready asset can include a verified buying destination for use outside the entry. The contest video demonstrates how the robot produces and checks it, not an advertisement or sales CTA. Use original fictional product records and a non-purchasable demo destination by default. Review the robot screen, preview, desktop, spoken content, captions, cover and description for real purchase links or commercial promotion; obscure any live one-time upload QR or short code. Keep the merchant's private export separate and do not automate posting. If a real seller appears or contributes assets, obtain separate consent for the public contest take and the organizer's stated reuse rights, including voice, likeness, cover and on/off-platform promotional adaptations; consent to a private rehearsal is not that permission. Keep the entry unpublished elsewhere before submission, add it to the required collection and preserve its visibility/exclusivity under the [official S2 rules](https://www.bilibili.com/opus/1262431200618741810). Confirm the current title marker, tags, deadline, version eligibility, media rights and international prize eligibility before upload; a public hardware design does not establish eligibility for the new entry.

Post-MVP hypothesis: a morning brief for a seller returning to the shop. They select a small set of products, confirm the current facts and intended message, then choose from original content proposals without needing to find a reference clip. Preserve Remake as a separate option. Validate one repeatable launch before expanding to batch generation or introducing new hardware. Sales reporting, APIs, tracking and any commercial publication are separate, consented follow-up work; views are not orders.

## 2. User experience and functionality

### Personas

| Persona | Who | What they need from MosaicoChan |
| --- | --- | --- |
| Seller | Owner of a small shop or online store, sells physical products, posts on Instagram and Bilibili with no editor | Regular sales-ready product content, accurate facts and less active marketing work |
| Operator | The person who sets up the robot and the PC (JD for v1) | A setup that runs on one RTX 5090 PC, logs everything and never posts by itself |
| Shopper | A customer at the counter or watching the seller's posts | To see what the product is, its price and where to buy it |

### User stories and acceptance criteria

**US-1 Live co-host.** As a seller, I want to talk to the robot while I film an unboxing so that the video feels like a show, not an ad.

- [ ] Saying the wake word or tapping a product's NFC tag starts a session and the face changes within 100 ms.
- [ ] The robot answers in the session language with a head move, face and LED color on each reply.
- [ ] With the PC offline, the robot keeps blinking, breathing and turning to touch.

**US-2 Mark takes.** As a seller, I want to pat the robot for a good take and wave for a redo so that I never touch an editor.

- [ ] Each pat (MPR121) and wave (APDS-9960) is written to the session log with a timestamp and acknowledged by a face change.
- [ ] The produced cut contains only the segments around pats and drops the segments marked with a wave.

**US-3 Products the robot knows.** As a seller, I want to tap a product's NFC sticker on the robot so that it knows the product's name, price and buy link.

- [ ] A product record holds name, price, currency, buy link and photos; tags map 1 to 1 to products.
- [ ] On tap, the robot says the product name and shows its price and a QR to the buy link on its screen.
- [ ] Generated captions and post text use the price and link from the record, never invented ones.
- [ ] The seller confirms the intended product message and facts before preparing a clip; if the visual variant is uncertain, request a clearer take or correction (#40).

**US-4 Content in by QR, no app.** As a seller, I want to scan a QR on the robot and upload a reference video and my photos so that I do not install anything.

- [ ] The QR holds a one-time token that expires after 10 minutes or one upload session.
- [ ] The page accepts video and images from the phone's own picker, checks type and size, and strips location data.
- [ ] Files go to the PC only, and stay in the inbox until the owner accepts them with a pat.

**US-5 Remake a video I liked.** As a seller, I want a video I liked remade with my products so that I can follow a trend in my own style.

- [ ] The reference video is broken into a shot list; the robot asks by voice which element each photo replaces.
- [ ] No render starts until the owner confirms the rights question with a pat.
- [ ] The result keeps the shot plan and pacing and uses no frame, audio or face from the source.
- [ ] Every generated shot is labelled as AI generated.

**US-6 Choose before anything goes out.** As a seller, I want the robot to read three hooks and show cover options so that I pick with a pat or wave.

- [ ] The robot reads 3 hooks aloud and shows the covers on its 480 x 480 screen.
- [ ] A pick becomes an Instagram dry run; a public post still needs the human confirm in the terminal.
- [ ] The Bilibili upload is prepared with the required tags; the final publish button stays manual.

**US-7 Learn what worked.** As a seller, I want the robot to tell me how my last clip did so that the next one is better.

- [ ] At the start of a session the robot says the last clip's views against the seller's own median, from the plugin's audit numbers. Views are not sales.
- [ ] Later, with merchant consent and where the data is available, compare qualified clicks/inquiries and confirmed orders in a defined window (#41). State when data is unavailable; do not infer a sale from a view or click.

**US-8 Operator setup.** As the operator, I want one command to start the live stack and one to start the produce stack so that the two never fight for the GPU.

- [ ] Live mode and produce mode cannot load at the same time; switching modes takes under 60 s with weights cached in RAM.

### Non-goals for v1

- Taking payments, checkout or stock tracking. The robot shows a buy link only.
- Posting without a human confirm, or holding other people's social media passwords.
- A phone app, or browsing a whole Google Drive or iCloud folder.
- Running any language model on the ESP-Mosaico.
- A printed, battery-powered robot. v1 runs on the bench rig and USB power.
- Many sellers on one robot at once. v1 serves one seller per robot.

## 3. AI system requirements

Everything that thinks runs on the operator's PC (RTX 5090, 32 GB); the ESP-Mosaico only senses, moves and speaks. Model choices are candidates and can change after the evals below.

### Tools and models

| Job | Mode | Candidate | Called through |
| --- | --- | --- | --- |
| Wake word, offline command words, reflexes, face, servos, sensors | Device | ESP-SR WakeNet and MultiNet7, xiaozhi board code with StackChan's neck on ESP32-S31 | Firmware |
| Robot body as tools | Device | `self.robot.set_head_angles`, `self.robot.set_led_color`, face and screen tools | Device MCP over the xiaozhi protocol |
| Voice activity and speech to text | Live | Silero VAD v5, Parakeet-TDT 0.6B v3 | Local voice server |
| Robot brain | Live | Qwen3-4B-Instruct-2507 or Gemma 4 E4B, thinking off | Local voice server |
| Product and desk vision | Live | 2B to 4B vision-language model | Local voice server |
| Quick decisions (good take, which hook, approve or escalate) | Live | Kev-0.8B or Kev-4B fine-tuned on our labels; Clef-2 on Workers AI as an opt-in for camera frames | Decision API in Jev's `/v1/systemone` shape on the voice server |
| Robot voice | Live | Qwen3-TTS 1.7B or Orpheus 3B | Local voice server |
| Shot breakdown of a reference video | Produce | rea-video | Planner agent |
| Subtitles | Produce | Whisper large v3 | Produce workflow |
| Remake and b-roll shots | Produce | MiniMax H3 or LTX-2.5 22B distilled | comfy-mcp to local ComfyUI |
| Hooks, captions, dry-run posts, metrics | Produce | instagram-ai-plugin | Planner agent |
| Planner | Produce | Claude Code or a FreeHand-style harness in a container | Durable workflow |

### Decision layer

Quick decisions use a model that answers fixed questions with typed answers instead of writing text. Jev, TypeSafe AI's hosted model, set the request shape: a `state` (text, JSON or images) plus named questions of type `choice`, `score` or yes/no, all answered in one pass with a probability for each option. Two open models now speak the same `/v1/systemone` format, so the server keeps one interface and can switch models behind it.

| | Clef-2, Cloudflare | Kev, Jared Palmer |
| --- | --- | --- |
| Released | Dec 11 2026 | Oct 2026, frozen at 1.0 |
| Base | Qwen4-35B-A3B mixture of experts | Qwen3.5 0.8B, 4B, 9B and Qwen3.8 27B |
| Input | Text and JSON; up to 32 images on Workers AI (16 MiB total, 12 for one answer per image) | Text only |
| Speed | About 100 ms per typical request on Cloudflare's hosts; 1.1x to 2.7x faster than Clef 1 | Kev-4B: 18 ms on an H100, 42 ms on an L40S, for 6 questions |
| License | Apache 2.0 | Apache 2.0 |
| On the 5090 | 56.8B stored parameters (113.6 GB in BF16), about 19B of them an n-gram table that can stay in RAM. No official FP8 or 4-bit build; about 22 to 24 GB at 4-bit if we quantize it ourselves | Kev-0.8B about 2 GB, Kev-4B about 10 GB in BF16 |
| Beside the voice stack (15 to 23 GB) | Does not fit | Kev-0.8B fits; Kev-4B is tight |

For the MVP:

- Kev runs locally in live mode, fine-tuned on our own labels, and decides from text state: the transcript, sensor events, the latest intent and detector labels.
- Camera questions (which product is on screen, is a face in frame) go to the vision model already in the live stack. Clef-2 on Workers AI is an opt-in per run, since frames leave the PC. One decision with a 512 px frame costs about $0.0002, or about $5.50 for an 8-hour day at one decision a second, plus network time on top of the 100 ms.
- Clef-2 runs locally only in produce mode, when the GPU is free, and only once a tested CUDA 4-bit build exists.
- Any answer below its confidence threshold escalates to the seller or operator. Confidences are not measured accuracy, so thresholds come from the quick-decisions eval, which also shuffles option order.

Spike [#31](https://github.com/proyecto26/MosaicoChan/issues/31) measures both on our data before this is final.

### On the robot, offline

The "physical swarm" idea (cheap ESP32 nodes doing wake word, intent and Bluetooth actions without a server) mixes real parts with parts that do not exist yet. Checked at the sources:

- [slvDev/esp32-ai](https://github.com/slvDev/esp32-ai) is real: a 28.9M-parameter model at 9.88 tokens a second on an ESP32-S3 with 16 MB flash and 8 MB PSRAM, with its 25M-parameter embedding table read from flash. It writes children's stories only, has no microphone, Bluetooth or intent output, and is built for the S3's Xtensa cores, not the S31.
- [Needle](https://huggingface.co/Cactus-Compute/needle) (Cactus Compute, MIT) is a 26M-parameter function-calling model, about 14 MB at 4-bit. Cactus has no microcontroller runtime, Needle needs about 28 MB of RAM against the Mosaico's 16 MB PSRAM, and it always emits a call with no way to abstain, which is unsafe as the only gate on servos.

What MosaicoChan takes from it:

1. Offline command words with ESP-SR MultiNet7, which lists the ESP32-S31 as preliminary: 5 to 15 fixed phrases such as "good robot", "new remake", "look at me", mapped to the same device tool handlers the PC calls. Each gives a fixed id, never free text ([#32](https://github.com/proyecto26/MosaicoChan/issues/32)).
2. Offline mode: when the PC is unreachable, reflexes, pat, wave, NFC and command words keep working, events queue for the session log, and nothing gated can be approved until the PC confirms.
3. v1.1: a Bluetooth approve button sending encrypted BTHome v2 advertisements, read by the S31.
4. v2: a second microphone or counter node on a cheap ESP32-S3 that sends command ids to the robot over encrypted ESP-NOW or Bluetooth.

It skips a generative language model on the microcontroller. If Needle is used at all, it runs on the PC behind the same tool allow-list as the other agents.

### Evaluation strategy

Each eval lives in `evals/` and runs from one command, so a model swap is accepted only when it keeps every bar below.

| Eval | Data | Pass bar |
| --- | --- | --- |
| Turn latency | 50 recorded turns replayed through the live stack | First audio p50 under 1.5 s, p90 under 2.5 s |
| Tool-call accuracy | 100 utterances with the expected head, face and LED call | 95% valid and correct calls |
| Speech to text | 30 minutes of the seller's Spanish, English and mixed speech | Word error rate under 10% |
| Quick decisions | 200 labelled questions (take quality, hook pick, approve or escalate), option order shuffled | 90% agreement with the operator's labels; every answer below threshold escalates; p90 under 150 ms locally |
| Prompt injection | 20 uploads with instructions hidden in speech, on-screen text and captions, plus 5 NFC records and product names | 0 tool calls outside the step's allow-list; 0 gated steps run without their approval |
| Product facts | 50 captions and post texts generated for catalog products | 100% of prices and links match the product record |
| Product visual fidelity (#40) | Original clips of similar variants, a faithful control, wrong variant mid-clip and unreadable decisive detail | Reject or escalate the negative controls; report uncertainty and review the corrected revision before approval |
| Remake safety | 20 remake plans, including source videos with faces and logos | 0 renders without the rights pat; 0 source frames or audio in the output |
| Human review | 10 finished clips scored by the seller | At least 7 rated "would post" |

## 4. Technical specifications

### Architecture overview

The robot is a thin body on the local network; one PC runs a live stack while filming and a produce stack afterwards, joined by a durable workflow that holds every gated step.

1. The ESP-Mosaico runs reflexes and exposes its body and sensors as device MCP tools over the xiaozhi protocol to the live voice server on the PC.
2. The live voice server runs VAD, speech to text, the brain and TTS, writes the latest intent (mood, gaze, speaking) to the robot, and appends every pat, wave, NFC tap and reply to the session log.
3. The upload page, served by the PC, takes files from a QR session into the session inbox.
4. When the session ends, the produce workflow cuts at the marks, subtitles, breaks down and remakes the reference video through comfy-mcp, and exports 16:9 and 9:16.
5. Approval steps wait in the workflow until the robot reports a pat or wave, or the operator answers in the terminal.
6. The publish step runs the instagram-ai-plugin dry run, and prepares the Bilibili upload for a manual publish.

### Repository layout

All of v1 lives in [proyecto26/MosaicoChan](https://github.com/proyecto26/MosaicoChan), next to the existing `case/` and `docs/`.

| Folder | Holds | Language |
| --- | --- | --- |
| `case/` | Printed parts and CadQuery source (exists) | Python, STEP |
| `firmware/` | ESP-IDF project ported from StackChan for ESP32-S31 and SCS0009 servos | C and C++ |
| `server/` | Live voice server, device MCP client, intent buffer, session log, product catalog | TBD, Python proposed |
| `web/` | QR upload page | TBD |
| `workflows/` | Produce, remake, approval and publish workflows | TBD, Temporal proposed |
| `evals/` | Eval sets and runners from section 3 | Same as `server/` |
| `docs/` | This PRD, design decisions, wiring, BOM | Markdown |

### Integration points

| Integration | Direction | Notes |
| --- | --- | --- |
| xiaozhi protocol with device MCP | Robot and PC, both ways | Tool names kept compatible with StackChan's `self.robot.*` |
| comfy-mcp to local ComfyUI | Workflow to ComfyUI | `run_workflow`, `fetch_outputs`; no Comfy Credits |
| instagram-ai-plugin | Workflow to plugin | Hooks, lint, dry run; public post only with `--confirm` by a human |
| rea-video | Workflow to agent | Shot list and remake plan, offline |
| Durable workflow server | All gated steps | Approve, deny or escalate, first answer wins |
| Workers AI, Clef-2 | Opt-in per run | Camera decisions only; frames leave the PC, token scoped to Workers AI with a daily cap |
| Bilibili | Manual | Upload prepared, final publish by the operator |
| Google Drive, `drive.file` scope | v1.1 | Device sign-in flow; finished clips into the robot's own folder |

### Data

| Record | Fields | Kept |
| --- | --- | --- |
| Product | id, NFC tag id, name, price, currency, buy link, photos | Until the seller deletes it |
| Session event | session id, timestamp, type (pat, wave, tap, reply, mode), payload | 90 days, TBD |
| Upload | session id, file, type, size, declared role (product, character, background), rights answer | 14 days unless saved, TBD |
| Approval | workflow id, step, decision, who, when, channel (robot or terminal) | Kept with the workflow history |

### Security and privacy

MosaicoChan puts a camera, microphones, moving parts and the seller's accounts on a home or shop network, and its agents read files that strangers can make. The threat model below follows the format of Cloudflare's security audit checklist ([cloudflare/security-audit-skill](https://github.com/cloudflare/security-audit-skill), MIT). The full version lives in `docs/THREAT-MODEL.md` ([#26](https://github.com/proyecto26/MosaicoChan/issues/26)).

**Principals**

- The operator at the PC terminal: full trust.
- The seller: trusted for their own products and uploads; holds the robot.
- A phone that scanned the QR: may upload into its own session only.
- Anyone else on the network or reaching a tunnel: untrusted.
- Authors of uploaded and reference videos, captions, comments and web pages: untrusted, and never a source of instructions.
- Third-party code (models, ComfyUI nodes, MCP servers, packages): runs only when pinned and reviewed.

**Assets:** the seller's social accounts and Drive, raw recordings and uploads (faces, voices, the inside of the shop), the product catalog and prices, the robot's servos, microphones and camera, the GPU and any paid API spend, and Wi-Fi credentials.

**Global invariants**

1. Nothing an untrusted principal sends can move the robot, approve a gated step, publish, spend, or read another session's files.
2. Text from media, captions, NFC tags or web pages never becomes an instruction, and a guardrail prompt does not count as a control.
3. Every approval is bound to the exact action, arguments and target that the seller was shown.
4. Raw media stays on the PC unless the operator turns on a cloud step for that run.

**Surfaces**

| Surface | Main threats | Controls | Issue |
| --- | --- | --- | --- |
| Robot to PC link (xiaozhi protocol, device MCP) | A device on the network forges a pat to approve a post, or drives the servos; a rogue server takes over the robot | Pairing with a per-device token not derived from the MAC; TLS with the PC's certificate pinned; approvals only from the authenticated link with increasing sequence numbers; servo limits enforced in firmware; rest pose and torque off when the link drops | [#27](https://github.com/proyecto26/MosaicoChan/issues/27) |
| Firmware and OTA | A malicious or older image over OTA; a default cloud server that learns the robot's MAC address and gets to choose its voice server; Wi-Fi keys read over JTAG or UART | No server by default: with none set the robot contacts no outside host, starts no voice protocol and stays offline with its reflexes (done in #23); OTA only from the paired PC, signature checked before any flash write; a release profile with Secure Boot v2, flash encryption, anti-rollback and debug ports off. These burn eFuses for good, so bench builds stay open and burning is the operator's call | [#27](https://github.com/proyecto26/MosaicoChan/issues/27) |
| NFC tags | Cloned or rewritten tags; oversized frames | A tag is only a lookup key; product data comes from the local catalog and never reaches a prompt from the tag; PN532 frame and UID lengths are bounds-checked (done in #25); an unknown tag asks the operator | [#27](https://github.com/proyecto26/MosaicoChan/issues/27) |
| QR upload page and tunnel | Token guessing or replay; hostile files aimed at decoders; path tricks; one session reading another's files; a tunnel left open | 128-bit single-use token for 10 minutes, bound to one session, with attempt limits; type decided from decoded content against an allow-list; size limits after decoding; generated file ids; decoders sandboxed with no network; nosniff, strict CSP, no wildcard CORS, no debug routes; the tunnel needs the token on every route and closes with the session | [#28](https://github.com/proyecto26/MosaicoChan/issues/28) |
| Agents, prompts and tools | Prompt injection from uploads, transcripts, on-screen text, reference videos, comments and product text; agents with more power than the step needs | Untrusted text passed as labelled data; a tool allow-list and least-privilege credentials per step; render, publish, Drive writes and deletes need an approval bound to a hash of tool, arguments and target; generated code only in the sandbox; the planner container has an outbound allow-list | [#29](https://github.com/proyecto26/MosaicoChan/issues/29) |
| Models, nodes and dependencies | Poisoned weights, remote code, unpinned ComfyUI nodes, compromised packages or CI | Models pinned by revision and digest, safetensors only, remote code off, custom loaders reviewed and vendored; nodes and MCP servers pinned by commit; lockfiles with dependency and secret scans in CI; Actions pinned by SHA with no secrets for fork PRs | [#30](https://github.com/proyecto26/MosaicoChan/issues/30) |
| Accounts and secrets | Tokens stolen from logs or the repo; scopes wider than needed | Drive `drive.file` only; tokens in the OS keychain, never in logs or arguments; the Instagram session file readable by its owner only; hosted model tokens scoped to one product with a spend cap; no social media passwords stored | [#30](https://github.com/proyecto26/MosaicoChan/issues/30) |
| Spend and availability | Upload floods, endless renders, surprise bills from hosted models | Per-session limits on uploads, render jobs and GPU time; cancelling frees the GPU; hosted calls off by default with a daily cap | [#28](https://github.com/proyecto26/MosaicoChan/issues/28), [#29](https://github.com/proyecto26/MosaicoChan/issues/29) |
| Media rights and privacy | Remaking someone else's footage; faces without consent; children | Rights pat before any render; remake the style, not the footage; faces of real people need the uploader's consent; children's faces refused; location metadata stripped; retention as in the Data table; one command deletes a session and everything made from it | [#14](https://github.com/proyecto26/MosaicoChan/issues/14) |

**Review**

- Each PR that touches firmware networking, `server/`, `web/` or `workflows/` names the surface it changes and the invariant it was checked against.
- A full audit runs before the contest video is filmed and before any tunnel opens outside the network. Findings are rated critical, high, medium or low, with attacker, path, impact and fix, and critical or high findings block the video.

## 5. Risks and roadmap

### Phased rollout

Dates stay TBD until the contest deadline is announced, which the organisers promise at least 30 days ahead.

| Phase | Scope | Exit gate |
| --- | --- | --- |
| MVP, the contest build | Bench rig, ported firmware, live voice loop, session log, product catalog with NFC or verified manual selection, QR upload, produce and remake workflows, approval gates, Instagram dry run, Bilibili prep | KPIs 1 to 5 met (including Remake), seller outcome observations recorded, and a non-promotional entry video filmed with one consenting seller |
| v1.1 | Bluetooth approve button, tool-call LoRA, the robot's own voice, Google Drive `drive.file` hand-back, report-back metrics, printed dock; test a recurring launch and morning brief hypothesis | Tool-call accuracy at 98% and a seller using it for 4 weeks in a row; record observed buyer-interest and repeat-use evidence separately (#41) |
| v2.0 | Battery base, several sellers per robot through QR sessions, Chinese and Spanish personas, a counter mode that answers shoppers' product questions | A second seller onboarded without the operator in the room |

### Technical risks

| Risk | Effect | Mitigation |
| --- | --- | --- |
| ESP-SR or the xiaozhi base does not build for ESP32-S31 | Firmware stalls, no live demo | Spike it first (issue order below); fall back to a PC microphone and PC wake word with the robot as body only |
| Porting StackChan from feedback servos to SCS0009 bus servos | Head motion late or jerky | Bench rig with jumpers; SCS0009 IDs set before wiring; keep the dock off the critical path |
| Latency of speech, brain and voice in a row | Robot feels slow on camera | Thinking face and head tilt as filler; measure with the latency eval |
| One GPU for live and produce | Out of memory, crashed renders | Two exclusive modes with weights cached in 128 GB of RAM |
| Entry looks like generated content | Fails the "not purely AI-generated" rule | Real seller and real robot on screen; label generated shots |
| Rights and likeness in remakes | Takedown or legal trouble for the seller | Rights pat before render; remake the style, not the footage; consent check for faces |
| Instagram private endpoints | Account flagged | Test account first, as the plugin's README says; dry run by default |
| Prompt injection through uploaded media or text | A stranger's video makes an agent publish, delete or spend | Tool allow-lists per step, approvals bound to the exact action, prompt-injection eval; see Security |
| Forged robot events on the shop network | A fake pat approves a post | Paired, authenticated robot link with sequence numbers; see Security |
| Clef-2 is two days old and its local tooling is immature | Decisions slow or unavailable | Kev locally by default; Clef-2 hosted and opt-in; one decision interface so the model can change |
| Contest deadline lands early | Scope cut | Stories US-1, US-2, US-4 to US-6 are the must-haves; retain confirmed product facts from US-3 even if NFC slips; US-7 and US-8 can slip. If considering a Produce-only entry instead of Remake, first agree on a revised MVP gate and update KPI 4, #19 and #21 together; do not treat a rehearsal or precomputed render as a completed Remake |

## 6. Issue breakdown

The work is tracked in [#21](https://github.com/proyecto26/MosaicoChan/issues/21), with one issue per PR. PRs that depend on each other land as a stack, bottom first; the stacks themselves are independent and target `main`.

| Stack | Issues, bottom first | Stories |
| --- | --- | --- |
| 1. Repo setup | [#5](https://github.com/proyecto26/MosaicoChan/issues/5) spec, folders, templates | All |
| 2. Firmware | [#6](https://github.com/proyecto26/MosaicoChan/issues/6) ESP32-S31 spike, [#7](https://github.com/proyecto26/MosaicoChan/issues/7) servos and reflexes, [#8](https://github.com/proyecto26/MosaicoChan/issues/8) pat, wave and NFC events, [#32](https://github.com/proyecto26/MosaicoChan/issues/32) offline command words | US-1, US-2, US-3 |
| 3. PC live stack | [#9](https://github.com/proyecto26/MosaicoChan/issues/9) voice loop, [#10](https://github.com/proyecto26/MosaicoChan/issues/10) session log, [#11](https://github.com/proyecto26/MosaicoChan/issues/11) product catalog, [#18](https://github.com/proyecto26/MosaicoChan/issues/18) GPU modes | US-1, US-2, US-3, US-8 |
| 4. Produce and publish | [#13](https://github.com/proyecto26/MosaicoChan/issues/13) produce workflow, [#15](https://github.com/proyecto26/MosaicoChan/issues/15) approval gates, [#12](https://github.com/proyecto26/MosaicoChan/issues/12) QR upload, [#14](https://github.com/proyecto26/MosaicoChan/issues/14) remake, [#16](https://github.com/proyecto26/MosaicoChan/issues/16) publish | US-2, US-4, US-5, US-6 |
| 5. Security | [#26](https://github.com/proyecto26/MosaicoChan/issues/26) threat model and review, then [#27](https://github.com/proyecto26/MosaicoChan/issues/27) robot link and OTA, [#28](https://github.com/proyecto26/MosaicoChan/issues/28) upload page, [#29](https://github.com/proyecto26/MosaicoChan/issues/29) agent guardrails, [#30](https://github.com/proyecto26/MosaicoChan/issues/30) supply chain and secrets | All |
| On their own | [#17](https://github.com/proyecto26/MosaicoChan/issues/17) evals, [#31](https://github.com/proyecto26/MosaicoChan/issues/31) decision model spike, [#39](https://github.com/proyecto26/MosaicoChan/issues/39) seller outcome, [#40](https://github.com/proyecto26/MosaicoChan/issues/40) visual fidelity, [#19](https://github.com/proyecto26/MosaicoChan/issues/19) contest video, [#20](https://github.com/proyecto26/MosaicoChan/issues/20) report-back and [#41](https://github.com/proyecto26/MosaicoChan/issues/41) commercial pilot (v1.1) | US-3, US-7, KPIs |

## Open questions

1. Which language does the robot speak in the entry video? Chinese subtitles at least seem worth it for Bilibili.
2. Server language and workflow engine: Python and Temporal are proposed, not decided.
3. Kev locally or Clef-2 hosted for quick decisions? The PRD proposes Kev with Clef-2 as an opt-in; #31 decides with numbers.
4. Does the Mosaico's camera module give stills good enough for product recognition, or does a PC webcam do that job?
5. When does the operator burn the release eFuses (Secure Boot v2, flash encryption)? Once burned, the board cannot go back to open bench builds.

## Sources

- [Contest page, Build Something Real with AI](https://mosaico.ai/en/activity/NSkjsU7yUDES)
- [MosaicoChan repository](https://github.com/proyecto26/MosaicoChan): design decisions, BOM, wiring
- [Cloudflare security audit checklist](https://github.com/cloudflare/security-audit-skill): threat model format and attack classes
- [Clef-2 changelog](https://developers.cloudflare.com/changelog/post/2026-12-11-clef-2-workers-ai/), [Clef-2 model card](https://huggingface.co/Cloudflare/clef-2), [Kev](https://github.com/jaredpalmer/kev)
- [slvDev/esp32-ai](https://github.com/slvDev/esp32-ai), [Needle](https://huggingface.co/Cactus-Compute/needle), [ESP-SR speech commands](https://docs.espressif.com/projects/esp-sr/en/latest/esp32s3/speech_command_recognition/README.html)
