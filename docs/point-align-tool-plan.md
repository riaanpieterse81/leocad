# Point Align Tool Implementation Plan

Status: In progress  
Branch: `feature/point-align-tool`  
Last updated: 2026-07-30

## Summary

Add an interactive **Align** tool to LeoCAD that moves and rotates one selected
piece by matching an anchor on that piece to an anchor on another piece. The
workflow is inspired by Fusion's Align and Joint Origin tools:

1. Select the piece to move.
2. Activate **Align** from the Tools menu or toolbar.
3. Choose a source point or face on the selected piece.
4. Hover over a target piece to preview candidate anchors and the resulting
   placement.
5. Choose the target anchor to apply the transform as one undoable edit.

The tool must work with ordinary LDraw parts without changing the LDraw file
format. It will provide progressively richer anchors depending on what can be
determined reliably:

| Support level | Available anchors | Coverage |
| --- | --- | --- |
| Universal | Exact clicked surface point, part origin, bounding-box center and face centers | All rendered parts |
| Geometry-derived | Triangle vertices, edge midpoints and coplanar patch centers | Best effort, depending on mesh topology |
| Primitive-derived | Connector centers and axes recovered from known LDraw primitive references | Parts that use recognized connector primitives |
| Semantic | Pin, axle, hole and other connector centers/axes | Parts with connector metadata |

This plan deliberately separates the alignment interaction and transform
engine from the source of anchor data. Geometry-derived and future semantic
anchors will use the same representation.

## Motivation

Grid snapping works well for conventional bricks but does not solve connections
whose useful axis or center is not on the current grid, such as inserting an
axle or Technic pin into a motor or wheel. Increasing or reducing the movement
grid cannot express the intended connection and may make other placements less
convenient.

An explicit two-anchor operation provides a deterministic alternative. It also
remains useful for unusual parts that have no known connection metadata.

Relevant upstream discussions:

- [Issue #253: Technic snapping](https://github.com/leozide/leocad/issues/253)
- [Issue #707: Contextual snapping](https://github.com/leozide/leocad/issues/707)
- [Issue #1020: Grid snapping regression](https://github.com/leozide/leocad/issues/1020)

The point-align tool is a separate feature from the grid correction for #1020.

## What the part format can support

LDraw type 1 records give every piece instance a translation and a 3x3
orientation matrix. LeoCAD can therefore save the result of an alignment as a
normal part transform; no new model record or file-format extension is needed.
Submodel instances can use the same transform composition already used by view
ray tests.

LDraw geometry does not define CAD-style faces, hole centers or connector
types. It consists primarily of subfile references, lines, triangles and
quadrilaterals. Consequently:

- An exact clicked point and the triangle under the pointer can be obtained for
  every rendered mesh.
- A large flat face can often be reconstructed by joining adjacent coplanar
  triangles, but this is an inference rather than part metadata.
- The intended center and compatibility of a pin, axle or hole cannot be
  determined reliably from arbitrary geometry alone.

See the [LDraw file format specification](https://www.ldraw.org/article/218.html)
for the underlying model representation.

For exact Technic connections, a later phase can load connection definitions
from the [LDCad Shadow Library](https://github.com/RolandMelkert/LDCadShadowLibrary).
That data is not part of the official `complete.zip`, and its CC BY-SA 4.0
license requires an explicit distribution decision before it could be bundled
with LeoCAD. Loading a separately installed shadow library avoids coupling the
initial Align tool to that decision.

## Goals

- Provide a discoverable Align command with menu, toolbar, icon, status text
  and cursor integration.
- Align one selected piece to geometry on another piece without depending on
  the movement grid.
- Support both translation and orientation, with a live placement preview.
- Keep the operation non-destructive until the target is confirmed.
- Commit the result as one undoable model edit.
- Work inside the active model and active submodel coordinate systems.
- Establish an anchor API that can later accept exact connector definitions.
- Retain a useful manual fallback for parts without semantic metadata.

## Non-goals for the first release

- Automatically finding and snapping to the nearest compatible connection
  while dragging a part.
- Physically validating collisions, insertion depth or whether a LEGO
  connection is legal.
- Inferring pin-versus-axle compatibility from mesh geometry.
- Aligning a multi-piece selection or restructuring submodels.
- Persisting custom connector definitions in LDraw files.
- Bundling the LDCad Shadow Library.

## Proposed interaction

### Entry and selection

- Add **Align** beside Move and Rotate in the Tools menu and toolbar.
- Enable the command only when exactly one piece is selected in the active
  model. The selected piece is the moving piece.
- Activating the command enters `ChooseSource` state and displays a concise
  prompt in the status bar.

### Source anchor

- Hovering the selected piece highlights the surface hit and nearby candidate
  anchors.
- Clicking records the source anchor in piece-local coordinates.
- The moving piece remains in its original position while choosing the target.

### Target anchor and preview

- In `ChooseTarget`, ray tests ignore the moving piece so geometry behind it is
  selectable.
- Hovering a target anchor draws both anchor frames and a translucent or
  outlined preview of the moving piece in its proposed transform.
- Clicking accepts the transform. Escape cancels and restores the original
  state. Right-button drag retains its normal camera-orbit behavior without
  leaving Align.

### Orientation controls

A point alone determines translation but not orientation. Each oriented anchor
therefore carries a normal and, when available, a tangent forming a local
frame.

- Default behavior maps the source normal opposite the target normal so the
  two mating surfaces face each other.
- If no stable tangent exists, preserve the moving piece's current roll by
  projecting a current local axis onto the target plane.
- **Flip** reverses which side of the target is used.
- **Rotate by snap angle** rotates the preview around the target normal using
  LeoCAD's current rotation-snap setting. This supports fine 15-degree steps,
  diagonal 45-degree steps and the other existing snap choices without adding
  a separate Align preference.
- A **Position only** mode translates the source point to the target point
  without changing rotation.

The first implementation may expose these controls as shortcuts and status-bar
hints. Toolbar or small overlay controls can follow once the interaction has
been validated.

### Visual language

- Source anchor: persistent high-contrast marker with normal arrow.
- Hovered target: a different high-contrast marker with normal arrow.
- Other nearby candidates: smaller, subdued markers.
- Preview: visibly distinct from committed geometry and never selectable.
- Invalid target: no preview and an explanatory status message.

Markers should have a constant on-screen size and remain readable against both
light and dark parts.

## Technical design

### 1. Surface hit information

The current mesh intersection code tests exact triangles but only reports the
plane returned by the preliminary bounding-box intersection. Extend it to
return the actual closest primitive hit.

Proposed value type:

```cpp
struct lcMeshRayHit
{
    float Distance;
    lcVector3 Position;
    lcVector3 Normal;
    lcVector3 Vertices[3];
    int SectionIndex;
    int TriangleIndex;
};
```

Requirements:

- Handle indexed and textured triangle sections.
- Return position and vertices in the mesh's local coordinate system.
- Derive a normalized triangle normal and reject degenerate triangles.
- Propagate the hit through `lcPieceInfoRayTest` together with the complete
  part/submodel transform.
- Preserve the existing lightweight ray-test behavior for callers that do not
  request detailed data, or update all callers explicitly.
- Correctly transform normals with the inverse transpose if non-rigid
  transforms are possible; normalize after conversion to world space.

Likely files:

- `common/lc_mesh.h` and `common/lc_mesh.cpp`
- `common/object.h`
- `common/piece.cpp`
- `common/pieceinf.h` and `common/pieceinf.cpp`
- `common/lc_view.cpp`

### 2. Anchor representation

Introduce a value type independent of rendering and metadata source:

```cpp
enum class lcAlignAnchorType
{
    SurfacePoint,
    Vertex,
    EdgeMidpoint,
    CoplanarCenter,
    PartOrigin,
    BoundingBoxCenter,
    BoundingBoxFaceCenter,
    PrimitiveConnector,
    Connector
};

struct lcAlignAnchor
{
    lcAlignAnchorType Type;
    lcVector3 Position;
    lcVector3 Normal;
    lcVector3 Tangent;
    bool HasOrientation;
    bool HasTangent;
};
```

Anchor coordinates should be local to their owning piece or connection
definition. Convert to active-model/world coordinates only for hit testing,
rendering and transform calculation. Keeping anchors local makes them reusable
for every instance of a part and naturally supports submodels.

An anchor provider interface should allow candidates to be gathered from:

1. The exact mesh hit.
2. Generic part information such as origin and bounding box.
3. Mesh topology analysis.
4. An optional connector metadata provider.

### 3. Candidate discovery

Candidate selection should be screen-space based so it feels consistent at
different zoom levels:

- Always include the exact surface point under the cursor.
- Include qualifying vertices and edge midpoints near the cursor.
- Include part-origin and bounding-box anchors when they project near the
  cursor.
- Prefer semantic connector anchors over inferred geometry when both overlap.
- Sort by screen distance, then by anchor confidence/type priority.
- Cycle overlapping candidates with a keyboard shortcut rather than making an
  arbitrary hidden choice.

Avoid scanning every triangle on every mouse move. The initial implementation
can generate candidates only for the hit piece and cache any topology analysis
by `PieceInfo`/mesh identity.

### 4. Coplanar face centers

Treat this as a best-effort geometry provider, not a prerequisite for the base
tool:

1. Start with the hit triangle.
2. Build or retrieve an adjacency map using epsilon-welded vertex positions.
3. Flood adjacent triangles whose normals and plane distances are within
   tolerances.
4. Compute an area-weighted centroid and stable representative normal.
5. Reject very small, degenerate or ambiguous patches.

The centroid is not guaranteed to be inside a concave patch and mesh seams can
split what appears visually to be one face. If confidence is low, offer the
exact clicked point rather than presenting an inaccurate center as exact.

### 5. Connector axes and LDraw primitive hints

Connector centers frequently lie in empty space, so surface triangles cannot
represent them. An oriented axis anchor is needed for axle, pin and circular
holes. It should contain an origin, direction, optional start/end positions,
radius/type information when known, and a confidence/source value.

The official parts library provides a useful intermediate source between mesh
inference and external metadata. Many parts reference named primitives such as
`axlehole.dat` and `connhole.dat`. The mesh loader sees each type 1 reference
and its accumulated transform before flattening the geometry. A provider can
capture recognized references at that point and convert their local axes and
lengths into part-local anchors.

For example, `55982.dat` references `axlehole.dat` at the part origin with a
transform spanning local Z=0 to Z=20. This provides the wheel's otherwise empty
center axis and its front entrance at `(0, 0, 20)`. The LDCad shadow definition
independently reports the same front position.

This source is still heuristic rather than a formal LDraw connection standard:

- Primitive naming and usage are not guaranteed for every part.
- It does not always provide connector gender or compatibility rules.
- Optimized mesh caches currently discard primitive provenance, so connector
  hints must be cached explicitly or extracted in a separate source scan.
- External LDCad metadata remains the higher-confidence source when available.

Candidate priority should therefore be semantic metadata, recognized primitive
hints, geometry-derived anchors, then universal manual points.

### 6. Alignment transform

Represent oriented anchors as frames. For an orientation alignment, calculate
a delta transform that:

1. Maps the source normal to the negative target normal.
2. Resolves roll using the anchor tangents or the projected current piece axis.
3. Applies the requested roll-angle offset or flip.
4. Maps the rotated source position exactly to the target position.

Conceptually:

```text
rotation    = target_frame * inverse(source_frame)
translation = target_position - rotation * source_position
new_piece   = delta_transform * original_piece_transform
```

The concrete multiplication order must follow LeoCAD's existing matrix
conventions and must be covered by unit tests. Position-only mode uses identity
rotation and the source-to-target position delta.

The calculation should live in a small pure helper so it can be tested without
a view or OpenGL context.

### 7. Tool state and preview

Add an `Align` tool and a small state machine owned by the view:

```text
Inactive -> ChooseSource -> ChooseTarget -> Commit -> Inactive
                  |              |
                  +----Cancel----+
```

State should contain the moving piece, original transform, selected source,
hovered target, mode flags and preview transform. Do not repeatedly mutate the
model while hovering. Draw the selected piece using the preview transform, or
use the existing preview rendering path if it can represent a moved existing
piece cleanly.

On commit, apply the final piece transform through a model-level operation that
updates position and rotation keys at the current step and creates a single
history entry. Cancellation must not alter history or mark the model modified.

Likely files:

- `common/lc_commands.h` and `common/lc_commands.cpp`
- `common/lc_mainwindow.cpp`
- `common/lc_view.h` and `common/lc_view.cpp`
- `common/lc_model.h` and `common/lc_model.cpp`
- possibly `common/lc_viewmanipulator.*` for overlay drawing

### 8. Command and resources

- Add `LC_EDIT_ACTION_ALIGN` and `lcTool::Align` adjacent to Move/Rotate.
- Update every compile-time `lcTool`/`lcTrackTool` mapping and its array-size
  check.
- Add translated menu and status strings.
- Add 16x16 and 24x24 icons following the existing `action_*` convention.
- Register icons in `leocad.qrc` and initialize them with the other action
  icons.
- Add an Align cursor only if the standard selection cursor is not sufficiently
  clear during testing.

## Delivery stages

### Stage 0: Geometry feasibility spike

- Add a temporary diagnostic path that exposes the actual hit point, triangle
  normal and vertices.
- Validate coordinate conversion on simple parts, rotated parts and nested
  submodels.
- Inspect candidate quality on at least brick `3001`, axle `3705`, Technic pin
  `2780`, wheel `55982` and motor `5292`.
- Decide tolerances for degenerate triangles, coplanarity and screen-space
  candidate selection.

Exit criterion: clicking the visible surface of each test part consistently
produces the correct world-space point and normal.

### Stage 1: Anchor and transform core

- Add the detailed hit and universal anchor types.
- Represent both point/normal frames and connector axes.
- Implement and test position-only and oriented transform calculations.
- Add origin and bounding-box anchor providers.
- Prototype capture of known connector primitive transforms, starting with
  `axlehole.dat`, `axlehol8.dat` and `connhole.dat`.
- Keep the code independent of commands and UI.

Exit criterion: automated tests cover translated, rotated, flipped and nested
coordinate cases without rendering.

### Stage 2: Interactive Align MVP

- Add command, menu/toolbar action and tool state machine.
- Implement source/target selection, cancellation and live preview.
- Commit a single selected piece as one undoable action.
- Provide exact surface point, origin and bounding-box anchors.
- Provide recognized primitive-derived connector axes when available.
- Add position-only, flip and rotation-snap roll controls.

Exit criterion: a user can align an axle end to a chosen point on a motor and
undo/redo the operation, even before semantic connector centers are available.

### Stage 3: Geometry-derived anchors

- Add vertices and edge midpoints.
- Add cached coplanar patch analysis and centers.
- Add candidate ranking, visual confidence differences and overlap cycling.
- Measure hover performance on large models.

Exit criterion: centers of ordinary brick faces are easy to select, while
ambiguous geometry falls back predictably to surface points.

### Stage 4: Optional semantic connector provider

- Define the external connector metadata boundary and loader configuration.
- Parse the minimal LDCad shadow commands needed for cylindrical pin, axle and
  hole connections, including recursive subfile transforms.
- Match connector gender/type, dimensions and orientation.
- Present exact connector centers through the existing anchor UI.
- Document installation, discovery, attribution and license behavior.

Exit criterion: the known axle, pin, wheel and motor examples expose exact,
compatible connector anchors when metadata is installed, with no regression
when it is absent.

Automatic drag-to-snap can be considered only after this stage proves the
connector representation and compatibility rules.

## Implementation progress

### 2026-07-30: Stage 0 foundation

Implemented the first geometry spike:

- Added an opt-in detailed mesh hit containing the closest triangle's local
  position, normal, vertices, section index and triangle index.
- Preserved the existing bounding-box plane output so insertion and grid
  snapping behavior are unchanged.
- Propagated detailed hits through pieces, nested `PieceInfo` references and
  submodel transform accumulation.
- Added a debug-build hover diagnostic in Select mode: cyan outlines the hit
  triangle, white marks the hit point and magenta shows its normal.
- The diagnostic snaps to a triangle vertex within 16 screen pixels and changes
  the point marker to yellow. This validates vertex anchors such as the shared
  center vertex on the beveled end of axle `3705`.
- Triangle-edge midpoints are also candidates and use an orange marker. This
  covers rectangular faces whose triangulation places the visual face center
  at the midpoint of a shared diagonal, as seen on axle assembly `3705c01`.
- Inspection of `55982.dat` confirmed that its empty axle-hole midpoint cannot
  come from a hit triangle, but its `axlehole.dat` reference and transform can
  provide an exact axis/entrance anchor from `complete.zip`.
- Verified a clean debug compilation and executable startup with LeoCAD 25.09.

Manual visual validation remains for simple, rotated and nested instances of
the five representative parts. After that check, the temporary diagnostic can
be replaced by the reusable anchor overlay in Stages 1-2.

Manual validation subsequently confirmed correct hit triangles and normals on
the tested axle geometry. Vertex snapping found the shared center vertex on a
beveled axle end, and edge-midpoint snapping found the visual center of a
rectangular end split by a diagonal. Rotated and nested-submodel cases remain
in the Stage 0 test matrix while Stage 1 begins.

### 2026-07-30: Stage 1 connector-axis foundation

Implemented the first semantic anchor provider alongside the geometry fallback:

- The mesh loader recognizes `axlehole.dat`, `axl3hole.dat`, `axlehol8.dat` and `connhole.dat`
  references and preserves their fully accumulated transforms as typed axle or
  pin connection axes.
- `axlehole.dat` supplies a female axle axis, `axlehol8.dat` supplies a male
  axle axis, and `connhole.dat` supplies a female pin axis. This is intentionally
  a small initial allowlist; additional primitives require individual semantic
  verification before being added.
- Connection axes are converted from LDraw to LeoCAD coordinates with the mesh
  and serialized in the mesh cache. The cache format version was incremented,
  so the first run rebuilds existing cached meshes automatically.
- The debug hover diagnostic draws all recognized axes for the hovered part in
  bright green. This makes empty-space centers, such as the axle hole in wheel
  `55982`, visible without relying on a triangle beneath the cursor.

Connector discovery now uses a tested semantic primitive registry rather than
embedding part-number exceptions in the loader. The first registry expansion
adds `axlehol4.dat`, `beamhole.dat` and `peghole.dat`, which are the primitives
used by liftarm `32140`. This provides its open cross axle hole, its complete
beam-hole axis, and entrance-to-centre half-axes for the other round pin holes.
The half-axes preserve the exact surface anchor while making the two opposing
`peghole.dat` references meet as one continuous 20-LDU through-hole overlay.
`confric4.dat` supplies the male round-pin axis on axle pin `18651`, so both
sides of that part participate in typed compatibility checks.
Only primitives whose connector meaning and local axis have been verified are
added: matching file names heuristically would misclassify the many LDraw
primitives that draw only an edge, surface fragment or adjacent-hole negative.

This registry should be expanded by primitive family and backed by focused
tests. It can cover a large part of the official library, but cannot guarantee
every connection because LDraw has no standard connectivity field and some
parts construct holes as inline geometry. Complete coverage still requires the
optional semantic connector provider described in Stage 4; geometry anchors
remain the fallback when neither source is available.

Run `python3 tools/connection_audit.py /path/to/complete.zip` to list
connector-like primitives used by the installed parts library, ordered by
reference count. The report compares them with the built-in registry and shows
the primitive title so high-use semantic containers can be distinguished from
low-level edge, ring and negative-surface geometry before registration.

The next audited family expansion covers standard Technic one-sided and
extended connector holes (`connhol2.dat`, `connhol3.dat`), half-width beam
holes, reduced and two-sided-open axle holes, extended peg-hole entrances, and
the common frictionless pin containers `connect.dat` and `connect7.dat`.

The Stage 0 pink normal, cyan triangle and white/yellow/orange point overlay
has been removed from the normal Select tool. It was a development diagnostic,
not part of the Align interaction. Detailed triangle hits remain available
internally and Align continues to draw its own candidate feedback only while
the tool is active.

Manual validation is still required for wheel `55982`, axle `3705`, a motor
using `connhole.dat`, and rotated or nested instances before this provider is
promoted into the reusable Align anchor API.

Manual validation subsequently confirmed the short female axis through wheel
`55982` and the long male axis through axle `3705`. A random wheel without a
green axis was also observed; this is expected while primitive recognition uses
the deliberately small verified allowlist rather than guessing from names.

### 2026-07-30: Stage 1 transform core and Stage 2 interaction slice

- Added reusable point, plane and axis anchor types plus origin, bounding-box,
  triangle and primitive-connection providers.
- Connector axes now preserve a perpendicular tangent as well as their center
  direction. This lets cross-shaped axle profiles resolve roll instead of only
  becoming coaxial.
- Added a pure alignment calculation supporting position-only placement,
  opposing source/target directions, connector tangent matching and arbitrary
  roll-angle offsets.
- Added standalone tests covering position-only placement, oriented frames,
  180-degree opposition, 15- and 90-degree roll offsets and already-rotated
  instances.
- Added the first `Align` action, Tools menu entry, toolbar icon and interactive
  two-click flow. It uses the currently focused selected piece, accepts a source
  anchor followed by a target anchor, commits one undoable `Align` history
  action, and supports Escape cancellation.
- Target hover now calculates a non-mutating placement transform and renders a
  35%-opaque, focused-color preview of the moving piece with an opaque outline.
  The exact stored preview transform is committed on click, so preview and final
  placement share one calculation.
- Right-button drag uses LeoCAD's normal orbit tracking while preserving the
  selected source, hovered target state and Align tool. This avoids overloading
  a standard navigation gesture as cancellation.
- Target picking ignores the selected moving piece, allowing anchors on parts
  directly behind it to remain selectable.
- While choosing a target, `P` toggles position-only alignment, `F` flips the
  mating direction and `R` adds the current rotation-snap angle to the roll
  offset. A 15-degree fallback is used when rotation snapping is disabled.
  Align mode claims `F` and `R` before the existing viewpoint shortcuts; the
  normal shortcuts are unchanged outside this state.
- The status bar explains source/target selection and displays `P` as oriented
  or position-only, `F` as normal or flipped, and both the accumulated `R` roll
  and current snap step. This makes mode changes visible even while the pointer
  is over empty space.
- Manual validation confirmed right-button orbit, the translucent preview,
  position-only and flip modes, and roll driven by the current rotation snap.
  Candidate labels/cycling remain to be implemented.

Motor `54675` exposed the first concrete coverage gap: its nested drive hub uses
two transformed `axl3hole.dat` primitives instead of `axlehole.dat`. The
primitive is now verified as a female axle socket and produces two separate
20-LDU entrance axes through the recursively accumulated transforms. Manual
validation confirmed that Align inserts axle `3705` correctly from either
entrance. Related `axl3hol*` primitives will still be added only after their
individual semantics have been verified.

## Validation plan

### Automated tests

The repository currently has no dedicated test directory, so the first coding
stage should choose the smallest maintainable test integration supported by the
project's Qt build. At minimum, isolate and test these pure operations:

- Ray/triangle hit returns the closest hit and correct normal.
- Textured and untextured mesh sections behave identically.
- Anchor local-to-world conversion, including active submodels.
- Position-only source-to-target translation.
- Normal opposition and tangent alignment.
- Parallel, anti-parallel and near-degenerate normal cases.
- Flip and representative configured roll steps, including 15 and 90 degrees.
- Repeated preview calculation does not accumulate floating-point drift.

### Manual test matrix

| Scenario | Expected result |
| --- | --- |
| Brick face to brick face | Faces meet; roll remains predictable |
| Rotated brick to brick | Both position and orientation align |
| Axle end to arbitrary motor point | Exact chosen points meet without grid dependence |
| Position-only mode | Rotation is unchanged |
| Target behind moving piece | Moving piece is ignored during target picking |
| Nested submodel | Result is correct in active-model coordinates |
| Escape | Original model and undo stack are unchanged |
| Right-button drag during Align | Camera orbits and Align remains active |
| Accept, undo, redo | One complete alignment is reverted/restored |
| Step with animation keys | Keys follow existing move/rotate behavior |
| Large model hover | Preview remains interactive |
| Part without metadata | Universal anchors remain available |

### Recursive primitive connections

Connection metadata discovered in a preloaded primitive must be copied through
every parent primitive using the same accumulated transform as its geometry.
This is required for composite parts such as `11272.dat`: its centre axle hole
references `axlehol5.dat` directly, while the two perpendicular outer holes
reach that same semantic primitive through `bush0.dat` and `bush0a.dat`.
When a parent primitive has its own registered connection, that explicit
connection replaces inherited child connections so implementation fragments do
not create duplicate or partial axes.

### Semantic metadata fixtures

When Stage 4 begins, use small checked-in test fixtures rather than requiring a
user's full library. Cover recursive definitions and representative connectors
from `3705`, `2780`, `55982` and `5292`. Any fixture derived from the shadow
library must carry the required license and attribution.

## Acceptance criteria for the first pull request

The first reviewable pull request should target Stages 0-2 and satisfy all of
the following:

- Exactly one selected piece can enter the Align workflow.
- Source and target surface points can be selected on arbitrary rendered parts.
- The target cannot accidentally be the moving piece.
- The preview matches the committed result.
- Position-only and normal-based orientation both work.
- Flip, roll, cancel, undo and redo behave deterministically.
- Grid snap settings do not change the chosen anchor positions.
- Existing select, move, rotate, insert and train-track connection behavior is
  unchanged.
- Models save as ordinary LDraw transforms and reopen in the same placement.
- Unsupported or ambiguous face centers are not presented as exact semantic
  connections.

## Risks and mitigations

| Risk | Mitigation |
| --- | --- |
| Mesh normal or winding is inconsistent | Normalize, handle degeneracy and allow Flip; validate representative unofficial parts |
| Flat faces are split across primitives/subfiles | Epsilon-weld adjacency and label the result best-effort; preserve exact point fallback |
| A normal does not determine roll | Use tangents where available and a deterministic projected-axis fallback |
| Preview modifies model/history repeatedly | Keep preview transform in view state and commit once |
| Large meshes make hover expensive | Analyze only the hit piece and cache topology by mesh identity |
| Submodel coordinates produce incorrect transforms | Keep anchor ownership/local coordinates explicit and test nested transforms early |
| Semantic metadata is missing | Universal anchors never depend on metadata |
| External metadata creates licensing/distribution concerns | Keep the provider optional until maintainers approve a bundling strategy |
| Command enum changes break mapping tables | Update all mappings together and retain compile-time array-size checks |

## Decisions to confirm during implementation

These decisions do not block the geometry spike, but should be resolved through
an early interactive prototype:

- Whether source selection should default to the exact click or snap to the
  nearest displayed candidate.
- Whether shortcuts remain the best long-term controls for Flip, roll,
  Position only and cycling overlapping anchors after status-bar testing.
- Whether completing an alignment keeps the Align tool active for another
  operation or returns to Select.
- Whether the MVP should accept only one selected piece or also the focused
  piece when several are selected. The safer initial behavior is exactly one.
- Whether metadata is user-configured by path or discovered beside an LDraw
  library in Stage 4.

## Recommended first coding task

Implement Stage 0 as a narrowly scoped change: replace the current bounding-box
`HitPlane` result with an opt-in detailed triangle-hit structure and draw a
temporary point/normal diagnostic. Test it on the five representative parts
before adding the command or committing to face-center heuristics. This removes
the largest technical uncertainty while keeping the eventual UI and metadata
work independent.
