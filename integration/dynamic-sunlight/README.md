# Dynamic sunlight integration

Experimental checkpoint: saved on `experimental/dynamic-sunlight`, based on `Mix-ECpack`. Revision6 still has developer-reported animation/body shadow alignment and performance problems. Latest same-run Telescope logs report GPU blocked at draw-entry; shared GPU installation is not validated. Companion tools, GPU entry attempt and handoff notes are on the matching Telescope experimental branch (`integration/render-gpu/SUNLIGHT-EXPERIMENT.md`). Source-only checkpoint; generated assets and DLLs remain local.

Asset-driven building/attached-animation SHP relighting. Default auto binding is an opt-in through matching `.sun` data; no material means native drawing and no periodic sunlight redraw state. No art name, climate selection, source image or gameplay qualification is changed by the module.

Native fallback: disabled type/global, missing material, mismatched original indexed frame, unowned animation, unsupported draw branch, fog snapshot. Animations preserve original draw arguments; UseNormalLight defaults to constant lighting unless explicitly opted in. Shadow=no remains respected. Plain/tiled main animation branches preserve their native frames, palette, remap, translucency and offsets.

## Native ABI review

Verified against the game's native executable:
- 705E00: MOV EAX,[ESP+4] (4), SUB ESP,44h (3); thiscall16 DWORD arguments, RET40h at706609. Reentrant scope executes native preparation once; the final blit callback replaces matched image pixels while retaining native lighting/tint, palette and shadow eligibility.
- 422CA0: MOV AL,[8A0DF0] (5), animation thiscall entry. All three native epilogues at422FBF/42371B/4238A3 cover POP EDI/ESI/EBP/EBX + ADD ESP,100h (10); RET8 follows. Existing Phobos early-outs reach the paired epilogue.
- Reuses existing 4AED70 hook: fastcall ECX surface/EDX palette plus14 DWORD stack arguments, RET38h verified at4AF292. Body callers70645D/706532/706602 and main animation caller42382C/tiled4236FC are handled; nested native draws use a guard.
- Reuses70632E intensity callback,69E100 SHP unload,7258D0 removal,685659 scenario clear, Rules loading and existing per-Techno update. Existing animation shadow callbacks suppress only shadows registered in the owner's combined mask.

Five new declared intervals were checked against baseline Phobos and installed modules' published Syringe ranges, with no new overlap. Phobos baseline already has30 overlapping declaration pairs; this module leaves that count unchanged. The Telescope standalone full inventory checker reports those existing pairs and is not a clean baseline check for this branch. This is not a guarantee against undisclosed runtime patching or all GPU backends.

Build Release and run its binary privacy checks. No independent regression suite is required; developer verifies actual building/animation/shadows, climate, native art flags, scrolling, slopes, destruction and performance in game.

## Rendering limits

14 disjoint indexed masks approximate Lambert/reference lighting ratio while retaining native palette semantics; this is not a GPU shader. Mask budget32 MiB. Vertical column projection fills missing backsides approximately, samples receiving terrain and merges observed attached-animation masks once. Shadows refresh by light phase, animation shape and world/object position; camera scrolling reuses the relative projection. Projected columns are unioned before terrain sampling so overlapping columns do not repeat floor queries. changing ground updates on the next refresh. Component observations expire after one logic frame and are erased at removal, image unload, scenario clear and load. Frozen fog snapshots use their native path.

Generated `.sun` inputs are opened relative to the host EXE, not the launcher's working directory. Source PNG/GIF metadata contains only basenames. Diagnostic logs are capped and omit absolute paths.

## Resource reader revision 2

Auto bindings first probe the EXE-anchored temporary Sunlight directory while AudioVisual/Sunlight.TestDirectory=yes (default). On a miss, request basename.sun through the existing CCFile virtual API. An existing unreadable/invalid override retains native drawing rather than silently using a lower source. Explicit custom material subpaths retain their logical identity. No file-provider detour, hook declaration or search-priority override is added.

Telescope already chains HPK onto CCFile Exists/Open/Size/Read with the native memory-buffer provider, using GeneralName for all non-container extensions; .sun is eligible. Normal logical CCFile names therefore admit mounted MIX and the existing HPK provider, while absolute disk paths bypass package-name matching. Size/read/close continue on the same CCFile instance. Resource-read diagnostics have a separate bounded counter so build-up drawing cannot consume all source observations.

The batch exporter emits flat basename.sun entries; ZIP-compatible HPK uses Deflate and native archive loading, ordinary MIX emits the CRC index and uncompressed payload. File content hashes are verified after packaging. Neither changes in-memory material representation nor claims an equivalent memory saving. Game validation of the new .sun consumption path is still required; an older run's HPK readiness does not prove this build read its materials.

## Shadow spans revision 3

The reader accepts KSUN v1 (6 bytes/pixel) and v2 (8 bytes/pixel). V2 inserts a uint16 shadow-bottom plane between height and indexed pixels; values must not exceed the upper height. Projection fills only that interval. V1 keeps zero-bottom filled columns. No hook intervals, native art qualifications, resource priority or gameplay rules change.

The offline generator chooses a fixed height range across all exported frames, minimum512, increments64, maximum4096 leptons. A silhouette classifier (broad base and narrow tall upper section) estimates bounded upper spans from connected row runs. It does not match barracks IDs/hashes. The existing ggpowr fitted profile remains. Original indexed frames and frame numbers are retained. Authored maps retain their existing512-white contract; generated metadata records automatic ranges. Projection still has a2048-pixel per-side canvas limit; exceptionally large objects or low sun elevations can exceed it and omit the dynamic shadow.

Offline packet/frame checks and silhouette previews support this change; the developer must verify the deployed version in game, including occupied/damaged frames. No independent regression suite is added.

## Lazy frame resources revision 4

KSUN v3 retains the20-byte header and uses40-byte index records (uint32 source frame, uint32 FNV1a32, char[32] NUL-terminated resource basename). Frame resources are single-frame v1/v2 packets named S +24 lowercase SHA256 hex characters + .suf. Runtime validates dimensions, range, original frame/hash, payload size, per-pixel shadow bounds and indexed-pixel checksum before native-source matching. File names admit no paths. Resource requests retain the index's logical directory and use the existing CCFile provider; no new hooks or archive priority changes.

Material metadata is stable for a scenario. Pixel buffers are lazy and use a128MiB LRU budget. Frame leases pin only buffers currently being drawn/projected. Observed animation parts retain stable metadata pointers, reload their exact frame before projection and never hold dangling cache-buffer pointers. Eviction also drops that frame's generated masks. Old v1/v2 metadata is read without decoding every frame; reloads still open their original bounded file. Scene clear releases resident registration before destroying metadata. Other shadow/mask/source/ZIP/temporary allocations are outside the frame budget.

Offline export follows every .suf dependency, validates content-addressed names, deduplicates shared bytes, checks source provenance and backs up installs. Full original frame numbering remains unchanged. Missing/invalid resources retain native rendering. Independent gameplay qualifications are unchanged; large-animation behavior and full-map performance require developer game validation.

Package installation validates the actual archive SHA256, current INI/SHP provenance, unchanged root index hashes and complete dependency closure against the export manifest. It does not reopen every loose frame copy when the already-verified archive is the installation source. Append-only export may reuse compressed old entries only when every old root index remains selected and byte-identical; all resulting archive members are still read back and SHA256 checked. Changed/removed roots trigger a full rebuild. Rules-level turret references are included in offline discovery; VXL turrets are explicitly reported as native-rendering limitations.

## Native stack/cropped frames revision 5

Crash snapshot20261130-135746 matches the revision4 shadow-skip branch:423844/423849/42384C/42384D/42384E/42384F/423854 push seven DWORDs before the shared423855 callback. Jumping directly to4238A3 leaked28 bytes and caused RET8 to consume data instead of the saved return to5F4D03. The existing callback now routes through ADD ESP,1Ch / PUSH4238A3h / RET. It preserves the paired native scope epilogue, adds no hook interval, and emits eight bounded preparation diagnostics. Normal shadow fallback is unchanged.

Lighting layers now use native SHPFrame Left/Top and preserve full canvas Width/Height while storing occupied pixel rectangles. Oversized padded shadows first bound the actual projected columns, sample the same receiving terrain, and encode cropped frames; the merged owner shadow likewise respects frame offsets. Small shadow buffers keep their original path. A2048 limit applies to actual projection/receiver/merged rectangles, not empty source margins; remaining limits retain native-shadow fallback with bounded reasons. No pixel resampling, material coordinate changes or gameplay changes are introduced.

Authored tools expose an explicit height-white parameter (default512, max4096) and optional inverse-sRGB conversion (default off). Preflight rejects non16-bit single-channel height inputs and reports suspected color transfer/saturation without silently repairing them. The incoming.spaceccs PNGs are both2000×1920 RGBA8; their alpha matches source frame0, normal axes show128→188 transfer, and height precision must be re-exported. The supplied external log lacks sunlight revision evidence and ends during scenario loading; it is not proof of the GIF's runtime path.

## Native geometry and GPU coexistence revision 6

Native Techno DrawShape prepares foundation offsets, actual screen anchor, tint and depth once. The existing final CC_Draw_Shape callback then substitutes disjoint lighting masks and the merged shadow. Projection uses the actual final body anchor. Each lighting mask preserves the original frame rectangle, compression mode, flags and Color; separate per-bin cropping changed native bottom-depth gradients and RLE dither parity. The final merged shadow is RLE encoded, while intermediate union buffers remain raw.

Static body projection is cached independently from changing animation parts. Flat receiving cells reuse their first native GetFloorHeight result within a raster only: native47BAB5..47BAC1 bypasses subcoordinate arithmetic for SlopeIndex0. Slopes still use native per-position queries. Lighting masks use incremental byte accounting and LRU eviction over resident masks, replacing whole-material-frame scans and all-cache purges. The32MiB target can be exceeded by a single active/pinned frame, which is retained until its draw completes. No source pixels, animation frames or eligible buildings are omitted for performance.

Telescope may chain GPU drawing after this branch's verified single-callback Syringe dispatcher at4AED70. Both the Phobos callback and nonzero-return override remain intact. This enables existing GPU blitters to consume supported sunlight masks; it is not a single-pass normal-map shader, and projection/mask generation remain CPU work. Actual GPU presentation and frame rate require game validation. Optional exported CPU timing scopes join Telescope PerformanceDiagnostics only when its existing diagnostic switch is enabled; this module never enables recording.
