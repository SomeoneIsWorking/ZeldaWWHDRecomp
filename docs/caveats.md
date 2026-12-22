# Caveats

- 2026-12-23: releases of this version have no shader template (`tools/shadercache/template.bin`): ZeldaWWHDRecomp keeps
  its own in a private repository and packages forks without it. Shaders are compiled the first time they are needed.
  Lifted by a template made from this version's own play (`tools/shaderprep.py export`).
