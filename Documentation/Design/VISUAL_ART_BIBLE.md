# Visual art bible

**Mood:** clear mountain air, well-used equipment, natural light. It should look like a place you could walk to.

## Colour

| Role | Colour | Used for |
| --- | --- | --- |
| Actual | cyan `(0.16, 0.91, 0.82)` | result marks (circle) |
| Predicted | amber `(1.0, 0.62, 0.18)` | marker (diamond) |
| Rifle | blued steel, dark green polymer | barrel, action, stock |
| Equipment | warm white, graphite, bare steel | robot, plates, masts |
| Safety | orange | flags, vanes, collars |
| World | olive, grey rock, blue shade | terrain and foliage |

Cyan and amber glow only on things that carry information. Shape always repeats what colour says.

## Equipment

The rifle is a full-size bolt-action with a fluted barrel, muzzle brake, polymer stock and scope. It is an original design that follows the general layout of the type and copies no product. The bolt is a separate part that lifts, draws back and closes after each shot. Robots are rovers with a slab torso and a camera bar: no face, no skin, no clothing.

## Materials

Natural surfaces are photographed scans; man-made ones are generated. Nearly everything uses one PBR parent, `M_Surface` (colour, normal, packed occlusion/roughness/metallic). Paint chips to bare metal in the metallic channel. Terrain mixes each texture at two unrelated scales to hide repetition. Foliage bends from vertex colour, and trunks share the same bend so branches stay attached.

## Light

Sun, sky atmosphere, sky light and height fog, all driven by one hour value. Conventional shadow maps by default; Lumen and Nanite are not needed to reach the intended look.
