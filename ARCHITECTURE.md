# Architecture

ESPHome Elements is a display engine for ESPHome. It lets you describe multi-screen interfaces and procedural animations in YAML for LED matrices and color LCD panels. Instead of writing custom drawing code for every screen, you assemble small building blocks into a tree and let the engine handle layout, timing, scrolling, and screen switching.

## How It All Fits Together

The component (under `components/elements/`) splits its work between build time on your computer and runtime on the microcontroller. Doing heavy math once during compilation keeps startup instant and saves memory on small ESP32 boards.

At build time, Python validates the recursive YAML configuration, bakes color palettes and 3D shape meshes into constant flash tables, creates the runtime object tree, and wires up automations. At runtime, the root component connects that tree to ESPHome's main loop, the physical display refresh, and an optional live web preview.

```mermaid
flowchart LR
    YAML["YAML Config"] --> Build["Build-Time Validation & Codegen"]
    Build --> Flash["Precomputed Color & Mesh Tables"]
    Build --> Tree["Runtime Element Tree"]
    Flash --> Tree
    Loop["ESPHome Main Loop"] --> Tree
    Display["Display Refresh"] --> Tree
    Web["Web Preview (/preview, /stream)"] --> Tree
```

Four core ideas guide the design:

1. **One uniform abstraction**: Text blocks, images, animations, layout containers, screen selectors, and timers all share the same element interface. Any container or wrapper can hold any other element.
2. **Layout-free children**: Leaf elements do not need to know where they appear on screen. Layout containers and padding wrappers pass down a bounding rectangle, so a clock, text line, or shader behaves the same full-screen or inside a split pane.
3. **Two-way control flow**: State updates, visibility changes, and drawing flow down from the root to the leaves. Completion events bubble back up from leaves to their parents so multi-part screens can coordinate transitions on their own.
4. **Flash over heap**: Color gradients and 3D geometry are precomputed at compile time rather than calculated on the device.

## The Element Tree

Every node in the tree participates in four behaviors. It can report whether it currently has content to show (activeness), track whether it sits on the active display path (visibility), notify its parent when a display cycle finishes (completion), and draw into whatever region its parent gives it. A shared `FrameContext` (`frame_time`, `dt`, `read_only`) is passed into `update_state()` and `draw()` so all visible elements align to a single frame timestamp and non-live renders do not advance scrolling text or stateful simulations.

The elements fall into four roles:

| Role | Types | What They Do |
| :--- | :--- | :--- |
| Content | Text, images, rectangles, analog clock, weather, 26 animations, custom lambdas | Draw the actual pixels on screen |
| Composition | Flex (horizontal, vertical), overlay | Show multiple elements together and combine their activeness and completion |
| Selection | Priority, sequence, random | Show one active element at a time and skip inactive ones |
| Delegates | Timeout, repeat, padding | Wrap one element to constrain its timing, completions, or drawing bounds |

Content elements cover static strings, sensor-driven dynamic strings, clock-formatted strings, scaled images, solid or gradient rectangles, an analog clock face, procedural animated weather icons, and 26 procedural animations organized across base/custom (`animation_element`), 2D pixel shaders (`animation_shader`), stateful/particle simulations (`animation_simulation`), 2D SDF animations (`animation_sdf`), and 3D renderers (`animation_3d`). A custom element lets YAML configurations supply their own drawing and activeness logic when a built-in element is not enough. Text elements automatically report themselves inactive when empty, and scrolling text reports completion at the end of each pass across the screen.

Composition containers arrange several elements on screen at once, either stacked as an overlay or laid out along a row or column (`flex`, with `horizontal` and `vertical` shorthands). Flex containers can collapse inactive children so active ones expand, add gaps between siblings, align leftover space, and size children by fixed pixels or flex weights. Overlay containers draw layers directly when unblended or lazily allocate a single off-screen `ImageDisplay` canvas paired with `BlendDisplay` (a lightweight proxy that blends only drawn pixels using integer channel math for `normal`, `add`, `screen`, `multiply`, `lighten`, and `darken` modes with per-layer opacity). Each container also decides when it counts as active based on its children and how child completions roll up. By default, a container waits until every active, completable child finishes at least once before reporting completion itself, ignoring static or empty siblings.

Selection containers hold multiple screens and show one at a time. A priority selector always picks the first active child in its list. Sequence and random selectors step through active screens, keep a short history to avoid repeating recent random picks, and support a queue for interrupting the normal rotation with urgent screens. By default, both advance automatically when the active screen finishes or becomes inactive. Any selector can also animate screen switches with an optional lazily allocated `SelectTransition`: `slide_*` and `wipe_*` keep both screens live-animating via shifted bounds and `ScopedDisplayClip` with zero heap buffers, while `fade` and `dissolve` render both live screens into temporary `ImageDisplay` buffers and composite them with alpha blending or 4x4 Bayer ordered dithering.

Delegates wrap a single child to shape its timing or bounds without changing the child itself. A timeout wrapper sets a fixed duration, a minimum display time before a child's completion is accepted, or a hard maximum time limit. A repeat wrapper waits until its child completes a set number of times before reporting completion upward. A padding wrapper insets the child's drawing area by configurable margins on any side.

The Dishwasher screen in `elements.yaml` shows how these roles compose without extra automation scripts:

```mermaid
flowchart TD
    Root["Random Screen Selector (auto-advance)"] --> Timeout["Timeout (max 30s)"]
    Timeout --> Repeat["Repeat (2 cycles)"]
    Repeat --> Vert["Vertical Layout (active if any line has text)"]
    Vert --> Line1["Scrolling Status Line"]
    Vert --> Line2["Scrolling Notification Line"]
```

If both dishwasher sensors are empty, the vertical container reports inactive and the random selector skips the screen altogether. When one or both lines have text, the vertical container waits for every active line to finish scrolling, letting shorter lines loop while longer ones finish. The repeat wrapper waits for two full cycles, the timeout ensures the screen never stays up past 30 seconds, and the selector moves on to another screen automatically.

## From YAML to Flash

At compile time, a central registry maps each element type name to its YAML schema and code generator. Container and delegate schemas reference the registry recursively, so elements can nest to any depth while each type remains self-contained.

Automations attached to elements (such as showing, hiding, completing, or changing screens) are built in a deferred pass after the entire element tree exists. Because every element is already registered before any action is resolved, a trigger can safely target an ancestor, a child, or a sibling defined later in the YAML file without circular dependency issues.

Visual lookup tables are computed in Python during compilation as well. Color schemes convert palettes and gradient modifiers into smooth HSV gradients and emit deduplicated lookup tables into flash. Similarly, 3D polyhedral meshes are exported with deduplicated faces, edges, normals, and precomputed face-edge adjacency tables so the device renders 3D shapes with zero runtime mesh construction.

## How the Engine Runs

Two separate loops drive the tree at runtime:

1. **Control loop**: Runs continuously on ESPHome's main loop to reconcile visibility, evaluate selectors and timeouts, and fire lifecycle transitions.
2. **Render loop**: Runs whenever the physical display refreshes, clearing the frame and walking down only the active, visible branch.

Inside each control loop tick, visibility is updated both before and after element state updates:

1. **Reconcile prior changes**: Update visibility first so any screen switch triggered externally or during the previous frame hides the old screen before timers check elapsed time.
2. **Update state**: Let priority selectors pick the highest-priority active child, let sequence or random selectors move off screens that became inactive, and let timeout wrappers check if their timer expired.
3. **Propagate new visibility**: Update visibility again so any screen switch made during state updates triggers hide and show transitions before the next frame draws.

When an element transitions into view, its show hook resets timers, scroll positions, repeat counters, and animation clocks. When it leaves view, its hide hook lets stateful effects release temporary memory.

## Rendering and Bounds

Layout containers and padding delegates pass a bounding rectangle directly to their children along with the target display, avoiding intermediate wrapper objects. When a flex container draws, it allocates space along its main axis according to each child's flex basis, grow/shrink weights, gaps, and justification, then passes each active child's sub-rectangle downward. Padding delegates shrink that rectangle by their configured edge insets. Leaf elements draw directly onto the display within their given bounds and activate native display clipping only when needed. Both `OverlayBlender` and `SelectTransition` remain null pointers unless configured in YAML, adding zero heap allocations and zero inner-loop overhead when unused.

Text and images position themselves using an anchor (a relative fraction of the bounding rectangle plus a pixel offset) combined with alignment. Text elements cache their measured bounds until their string or origin changes and scroll smoothly across their bounds based on elapsed time. Images either draw at native resolution or downsample on the fly using box filtering. Animations advance relative to the moment they became visible, scaled by their speed setting.

If ESPHome's web server is enabled, `ElementComponent` also exposes a live `/preview` `<canvas>` page backed by a `/stream` binary feed. When a viewer connects, live display rendering routes through a lightweight `CaptureDisplay` proxy to capture RGB565 pixels in a single pass, compresses each changed frame with PackBits RLE (falling back to raw RGB565 if smaller), and streams it non-blockingly over HTTP without re-rendering on the web server task.

## Events and Completion Bubbling

Control and drawing flow top-down, while completion flows bottom-up from children to parents. Whenever an element completes, it runs any user automations attached to it and then notifies its parent.

Each parent decides what to do with that notification. A vertical or horizontal container tracks which active, completable children have finished and fires completion once all of them are done. A repeat wrapper counts those completions until its target count is met. A timeout wrapper lets the completion through only once its minimum duration has passed. Finally, a sequence or random selector checks that the completing screen is still the active one, and if auto-advance is enabled, switches to the next active screen.

```mermaid
sequenceDiagram
    participant Engine as Engine
    participant Selector as Random Selector
    participant Timeout as Timeout (max 30s)
    participant Repeat as Repeat (2x)
    participant Layout as Vertical Layout
    participant Line1 as Short Line
    participant Line2 as Long Line

    Engine->>Selector: Draw frame
    Line1-->>Layout: Pass 1 complete
    Note over Layout: Short line done, waiting for long line
    Line1-->>Layout: Short line loops and completes again
    Line2-->>Layout: Pass 1 complete
    Note over Layout: Both lines done, reset flags
    Layout-->>Repeat: Cycle 1 complete
    Line1-->>Layout: Cycle 2 completes...
    Line2-->>Layout: Cycle 2 completes...
    Layout-->>Repeat: Cycle 2 complete
    Note over Repeat: 2 cycles reached, reset counter
    Repeat-->>Timeout: Repeat complete
    Timeout-->>Selector: Screen complete
    Note over Selector: Advance to next active screen
    Engine->>Selector: Control loop updates visibility
    Selector->>Timeout: Hide old screen, show next screen
```
