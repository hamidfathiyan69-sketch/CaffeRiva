# Private display dependencies

These pure-Python sources are shipped with the local panel so fixing Persian
rendering requires **no pip/sudo/network access** on the user's Mint machine.
They are used only by `rtl.py`, never for installation or command execution.
They can be inspected/replaced in this directory; there are no binary modules.

| Package | Version | Upstream | License |
|---|---|---|---|
| arabic-reshaper | 3.0.0 | https://github.com/mpcabd/python-arabic-reshaper | MIT |
| python-bidi | 0.4.2 | https://github.com/MeirKriheli/python-bidi | LGPL-3.0-or-later |
| six | 1.17.0 | https://github.com/benjaminp/six | MIT |

Full license texts, copyright notices and wheel metadata are under `licenses/`.
Original PyPI wheel SHA-256 values are in `WHEELS.sha256`. Sources were extracted
from those wheels. The sole source modification is in `bidi/algorithm.py`:
`import six` becomes `from .. import six` to keep dependencies private. No
application-wide `sys.path` injection or global site-package replacement is used.

The unmodified source distributions/wheels for the exact versions are available
at https://pypi.org/project/arabic-reshaper/3.0.0/ ,
https://pypi.org/project/python-bidi/0.4.2/ and
https://pypi.org/project/six/1.17.0/ . The included source is the preferred form
for modification; Python runs it directly (no relinking or compilation required).
