# Caveats

- 2026-12-23: the shader template is recorded by hand (`tools/shadercache/record_template.py`) and is not in git. A release
  built without it, or after a change of the shader translation without a new recording, prepares fewer shaders and only the
  packaging output says so. A check in the release tools would lift it.
