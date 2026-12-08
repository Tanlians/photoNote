# ADR 0012: Pixel UI theme

- Status: Accepted (2026-12-08)
- Context: The Phase 6 frontend used a warm editorial style (soft paper
  gradients, serif display type, rounded cards). The desired visual direction
  is now a pixel-art UI inspired by Pixelium Design
  (https://github.com/shika-works/pixelium-design).
- Scope: visual theme only. Page structure, Vue components, API calls and data
  semantics stay unchanged.

## Decisions

1. Use Pixelium's core visual language as a reference, not as a runtime
   dependency: 4px pixel unit, Fusion Pixel typography, teal/sakura palette,
   hard 2–3px borders, square corners and offset hard shadows.
2. Keep the existing `styles.css` layout and add `pixel-theme.css` after it.
   This makes the theme auditable and reversible without rewriting every
   component.
3. Bundle the Fusion Pixel Simplified Chinese 12px proportional WOFF2 font under
   `frontend/public/fonts/` with its SIL OFL 1.1 license. The font is loaded
   with `font-display: swap`.
4. Use checkerboards/pixel grids instead of soft radial gradients for the body,
   hero cards, auth panel, profile header and empty image placeholders.
5. Use hard offset shadows (`4px 4px 0 ink`, `8px 8px 0 ink`) and translate
   interactions instead of blur/soft shadows.
6. Keep photos unpixelated; only UI surfaces and the pixel-grid backgrounds use
   the pixel aesthetic.
7. Preserve accessibility: focus outlines, contrast, reduced-motion handling,
   and mobile layouts remain.

## Consequences

- Positive: distinct pixel identity; no new JS dependency; easy rollback by
  removing the extra stylesheet import.
- Negative: the bundled font adds ~860 KB to the frontend assets; hard shadows
  and borders slightly increase CSS/visual density.
- Follow-ups: evaluate a dark pixel palette, pixel icon set, and a user-facing
  theme toggle if needed.
