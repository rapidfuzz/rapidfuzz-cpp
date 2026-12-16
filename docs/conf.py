# Configuration file for the Sphinx documentation builder.
# https://www.sphinx-doc.org/en/master/usage/configuration.html

from __future__ import annotations

import os
import re
import subprocess

project = "RapidFuzz C++"
copyright = "2021, Max Bachmann"
author = "Max Bachmann"

extensions = [
    "breathe",
    "sphinxcontrib.bibtex",
]
bibtex_bibfiles = ["refs.bib"]

primary_domain = "cpp"
highlight_language = "cpp"
exclude_patterns = ["_build", "guides/sequences.rst"]

html_theme = "furo"
html_favicon = "img/IconSmall.svg"
pygments_style = "monokai"
pygments_dark_style = "monokai"

html_static_path = ["_static"]
html_css_files = ["custom.css"]

# The API reference is read from the comments in the headers: Doxygen generates
# XML, which breathe turns into Sphinx directives.
doc_root = os.path.dirname(os.path.abspath(__file__))
repo_root = os.path.dirname(doc_root)
subprocess.run(["doxygen", "Doxyfile"], cwd=repo_root, check=True)

# Doxygen always writes an "#include <Header.hpp>" line for every class into the XML,
# which breathe renders. The pages already show the header to include, so drop it.
# The same goes for the CRTP base classes of the Cached* classes: their member functions are
# already listed in the class itself (INLINE_INHERITED_MEMB), the base class list only clutters
# the signature.
for _name in os.listdir(os.path.join(doc_root, "_doxygen", "xml")):
    if _name.endswith(".xml"):
        _path = os.path.join(doc_root, "_doxygen", "xml", _name)
        with open(_path, encoding="utf-8") as _f:
            _xml = _f.read()
        with open(_path, "w", encoding="utf-8") as _f:
            _f.write(re.sub(r"<(?:includes|basecompoundref)\b[^>]*>.*?</(?:includes|basecompoundref)>", "", _xml))
breathe_projects = {"rapidfuzz": os.path.join(doc_root, "_doxygen", "xml")}
breathe_default_project = "rapidfuzz"
breathe_domain_by_extension = {"hpp": "cpp"}

# put every parameter of long signatures on its own line
cpp_maximum_signature_line_length = 80
