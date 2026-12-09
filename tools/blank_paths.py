# usage: blank_paths.py <path> <file>...: every copy of <path> (either slash, any case) in the files becomes as many
# X characters, so no offsets move (tools/release_fast.sh: build paths inside zig's prebuilt runtime libraries).
import re
import sys

path = sys.argv[1]
forms = {path, path.replace('\\', '/'), path.replace('/', '\\')}
for name in sys.argv[2:]:
    with open(name, 'rb') as f:
        data = f.read()
    new = data
    for form in forms:
        new = re.sub(re.escape(form.encode()), lambda m: b'X' * len(m.group(0)), new, flags=re.IGNORECASE)
    if new != data:
        with open(name, 'wb') as f:
            f.write(new)
