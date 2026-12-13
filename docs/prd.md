# MosaicoChan PRD: a content robot for small sellers

Last updated: 2026-12-13. Tracking issue: #21.

MosaicoChan is a desk robot on the ESP-Mosaico that helps a small seller make, approve and publish social videos about their products, with no phone app. v1 is built to film one seller using it end to end for the Bilibili AI Creation Contest S2 video.

## 1. Executive summary

**Problem.** A small seller has products to sell but no time or skills to film, edit and post social videos every week, and the AI tools that could help need apps, accounts and prompts they will not learn.

**Solution.** MosaicoChan sits on the counter or desk, co-hosts a short filming session, takes the seller's photos and a reference video by QR code, remakes it with their products on a local GPU, and asks for a pat before anything is rendered or published.

**Success criteria for v1 (the hackathon build)**

| # | KPI | Target | How it is measured |
| --- | --- | --- | --- |
| 1 | Contest entry | One landscape Bilibili video of at least 60 s, with one real seller using the robot from wake to publish | Uploaded with the required tags and title prefix before the deadline (TBD) |
| 2 | Robot feels alive | Reflex reaction to a pat, wave or NFC tap in under 100 ms; first spoken word within 1.5 s p50 and 2.5 s p90 after the person stops talking | Session log timestamps over 50 turns |
| 3 | Brain drives the body | At least 95% of replies produce a valid robot tool call (head, face, LED) | Tool-call eval, 100 recorded utterances |
| 4 | Remake turnaround | A 30 s reference video plus 3 to 10 photos becomes an approved 9:16 clip in under 30 minutes | Workflow history on the RTX 5090 |
| 5 | No unapproved output | 0 renders without the rights pat and 0 posts without the human confirm | Audit of the durable workflow history |

## 2. User experience and functionality

### Personas

| Persona | Who | What they need from MosaicoChan |
| --- | --- | --- |
| Seller | Owner of a small shop or online store, sells physical products, posts on Instagram and Bilibili with no editor | Weekly videos about their products, made in minutes, nothing to install |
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

- [ ] At the start of a session the robot says the last clip's views against the seller's own median, from the plugin's audit numbers.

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
| Wake word, reflexes, face, servos, sensors | Device | ESP-SR WakeNet, StackChan modifiers ported to ESP32-S31 | Firmware |
| Robot body as tools | Device | `self.robot.set_head_angles`, `self.robot.set_led_color`, face and screen tools | Device MCP over the xiaozhi protocol |
| Voice activity and speech to text | Live | Silero VAD v5, Parakeet-TDT 0.6B v3 | Local voice server |
| Robot brain | Live | Qwen3-4B-Instruct-2507 or Gemma 4 E4B, thinking off | Local voice server |
| Product and desk vision | Live | 2B to 4B vision-language model | Local voice server |
| Quick decisions (good take, which hook, approve or escalate) | Live | 1B to 2B classifier with an Unsloth LoRA | Local voice server |
| Robot voice | Live | Qwen3-TTS 1.7B or Orpheus 3B | Local voice server |
| Shot breakdown of a reference video | Produce | rea-video | Planner agent |
| Subtitles | Produce | Whisper large v3 | Produce workflow |
| Remake and b-roll shots | Produce | MiniMax H3 or LTX-2.5 22B distilled | comfy-mcp to local ComfyUI |
| Hooks, captions, dry-run posts, metrics | Produce | instagram-ai-plugin | Planner agent |
| Planner | Produce | Claude Code or a FreeHand-style harness in a container | Durable workflow |

### Evaluation strategy

Each eval lives in `evals/` and runs from one command, so a model swap is accepted only when it keeps every bar below.

| Eval | Data | Pass bar |
| --- | --- | --- |
| Turn latency | 50 recorded turns replayed through the live stack | First audio p50 under 1.5 s, p90 under 2.5 s |
| Tool-call accuracy | 100 utterances with the expected head, face and LED call | 95% valid and correct calls |
| Speech to text | 30 minutes of the seller's Spanish, English and mixed speech | Word error rate under 10% |
| Quick decisions | 200 labelled questions (take quality, hook pick, approve or escalate) | 90% agreement with the operator's labels; every "unsure" escalates |
| Product facts | 50 captions and post texts generated for catalog products | 100% of prices and links match the product record |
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

- Uploads and recordings stay on the PC; no cloud model is called unless the operator turns it on per run.
- Upload tokens are random, single use, expire after 10 minutes, and the endpoint takes uploads only, with size and rate limits.
- The upload page runs on the local network for v1; a tunnel is opened only for a session and closed after it.
- Location metadata is stripped from every file on arrival.
- No social media passwords are stored by MosaicoChan; posting uses the plugin's own session on the operator's account.
- The planner and any desktop-control agent run in a container or a separate user account.
- Faces of children are refused, and faces of real people need the uploader's confirmation of consent.

## 5. Risks and roadmap

### Phased rollout

Dates stay TBD until the contest deadline is announced, which the organisers promise at least 30 days ahead.

| Phase | Scope | Exit gate |
| --- | --- | --- |
| MVP, the contest build | Bench rig, ported firmware, live voice loop, session log, product catalog with NFC, QR upload, produce and remake workflows, approval gates, Instagram dry run, Bilibili prep | KPIs 1 to 5 met and the entry video filmed with one real seller |
| v1.1 | Unsloth decision model and tool-call LoRA, the robot's own voice, Google Drive `drive.file` hand-back, report-back metrics, printed dock | Tool-call accuracy at 98% and a seller using it for 4 weeks in a row |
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
| Contest deadline lands early | Scope cut | Stories US-1, US-2, US-4 to US-6 are the must-haves; US-3, US-7 and US-8 can slip |

## 6. Issue breakdown

The work is tracked in [#21](https://github.com/proyecto26/MosaicoChan/issues/21), with one issue per PR. PRs that depend on each other land as a stack, bottom first; the stacks themselves are independent and target `main`.

| Stack | Issues, bottom first | Stories |
| --- | --- | --- |
| 1. Repo setup | [#5](https://github.com/proyecto26/MosaicoChan/issues/5) spec, folders, templates | All |
| 2. Firmware | [#6](https://github.com/proyecto26/MosaicoChan/issues/6) ESP32-S31 spike, [#7](https://github.com/proyecto26/MosaicoChan/issues/7) servos and reflexes, [#8](https://github.com/proyecto26/MosaicoChan/issues/8) pat, wave and NFC events | US-1, US-2, US-3 |
| 3. PC live stack | [#9](https://github.com/proyecto26/MosaicoChan/issues/9) voice loop, [#10](https://github.com/proyecto26/MosaicoChan/issues/10) session log, [#11](https://github.com/proyecto26/MosaicoChan/issues/11) product catalog, [#18](https://github.com/proyecto26/MosaicoChan/issues/18) GPU modes | US-1, US-2, US-3, US-8 |
| 4. Produce and publish | [#13](https://github.com/proyecto26/MosaicoChan/issues/13) produce workflow, [#15](https://github.com/proyecto26/MosaicoChan/issues/15) approval gates, [#12](https://github.com/proyecto26/MosaicoChan/issues/12) QR upload, [#14](https://github.com/proyecto26/MosaicoChan/issues/14) remake, [#16](https://github.com/proyecto26/MosaicoChan/issues/16) publish | US-2, US-4, US-5, US-6 |
| On their own | [#17](https://github.com/proyecto26/MosaicoChan/issues/17) evals, [#19](https://github.com/proyecto26/MosaicoChan/issues/19) contest video, [#20](https://github.com/proyecto26/MosaicoChan/issues/20) report-back (v1.1) | US-7, KPIs |

## Open questions

1. Which language does the robot speak in the entry video? Chinese subtitles at least seem worth it for Bilibili.
2. Server language and workflow engine: Python and Temporal are proposed, not decided.
3. Quick decisions through Jev's hosted API, or a local model fine-tuned with Unsloth?
4. Does the Mosaico's camera module give stills good enough for product recognition, or does a PC webcam do that job?

## Sources

- [Contest page, Build Something Real with AI](https://mosaico.ai/en/activity/NSkjsU7yUDES)
- [MosaicoChan repository](https://github.com/proyecto26/MosaicoChan): design decisions, BOM, wiring
