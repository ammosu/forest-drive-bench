# Environment notes (not creative direction)
- Started at the time in `STARTED_AT`. Use `date` to track the 6h budget, and leave enough time for the final full render and encode.
- GPU: RTX 4090, shared with the user's live desktop and other services. Keep your VRAM use under 12 GB, and split GPU work into short dispatches (well under 1 s each) so the desktop does not freeze or hit a driver timeout. System RAM: stay under 16 GB.
- The sandbox hides the GPU. Run GPU commands with escalated permissions (justification: need the local GPU for rendering). Escalate only for that; keep everything else in the sandbox.
- Available: g++, cmake, glslc, Vulkan headers/loader, ffmpeg. Not installed: Rust, CUDA, ninja. No sudo.
- Write only inside this directory. Never stop or change processes you did not start. Do not push, publish or upload anything.
- Put the final video at `out/final.mp4`, and keep dated preview stills/clips in `out/progress/`. Keep short notes on progress and how to rebuild in `NOTES.md`.
