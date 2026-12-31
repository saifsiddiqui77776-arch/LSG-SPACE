# Phase 6 · Astronomical systems

Amber and its satellites are fictional. The simulation uses kilograms, kilometres, seconds and radians, with +Y north. Draw sizes and orbital distances are scaled separately so the bodies remain visible on a phone. Camera speed is in scene units. Never use a rendered distance or radius as a physics input.

## Design and acceptance checks

1. Store physical parameters in a parent-first table. Reject invalid masses, radii, names and parents.
2. Evaluate bound two-body orbits at an absolute time. Check apsides, period closure, inclination, binary centre of mass and conserved quantities.
3. Rotate terrain about a tilted axis. A stationary surface camera should retain its local coordinates.
4. Compose satellite orbits with the planet's translation, independent of daily spin. Verify picking, focus, illumination and occlusion in both graphics APIs.
5. Check gravitational acceleration, escape speed and surface gravity against known reference values.
6. Separate navigation time from simulation time. Exercise pause, resume, slow, normal, fast and custom time through touch input. Check both aspect ratios and the packaged app.
