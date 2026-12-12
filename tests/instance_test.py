"""Exercise the actual single-instance process and a restart without closeEvent."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time


def wait_for(predicate, process):
    deadline = time.monotonic() + 6
    while not predicate():
        assert process.poll() is None, "Jot stopped unexpectedly"
        assert time.monotonic() < deadline, "Session did not reach expected state"
        time.sleep(0.05)


def main(root, binary):
    env = dict(os.environ, QT_QPA_PLATFORM="offscreen", QT_QPA_PLATFORMTHEME="",
               QT_QPA_PLATFORMTHEME_QT6="", XDG_STATE_HOME=str(root))
    folder = root / "jot" / "session"
    folder.mkdir(parents=True)
    state = folder / "session.json"
    content = "Café e um rascunho 🍂".encode()
    sha = hashlib.sha256(content).hexdigest()
    (folder / (sha + ".utf8")).write_bytes(content)
    draft = dict(id="a", title="Ideias", path="", diskHash="", modified=True, bom=False,
                 cursor=5, anchor=5, firstLine=0, xOffset=0, language="Texto simples", snapshot=sha)
    state.write_text(json.dumps(dict(version=1, tabs=[draft], active=0, nextNumber=2,
                                     fontSize=15, sidebar=False, wrap=False)))

    def session():
        return json.loads(state.read_bytes())

    doc = root / "teste.json"
    doc.write_text('{"id":103}')
    with subprocess.Popen([binary], env=env) as first:
        try:
            wait_for(lambda: (root / "jot/jot.sock").is_socket(), first)
            subprocess.run([binary, doc], env=env, timeout=4, check=True)
            wait_for(lambda: len(session()["tabs"]) == 2, first)
        finally:
            first.kill()

    last = state.stat().st_mtime_ns
    with subprocess.Popen([binary], env=env) as restarted:
        try:
            wait_for(lambda: state.stat().st_mtime_ns != last, restarted)
            recovered, saved = session()["tabs"]
            assert saved["path"] == str(doc)
            assert recovered["cursor"] == 5
            assert (folder / (recovered["snapshot"] + ".utf8")).read_bytes() == content
        finally:
            restarted.terminate()


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        main(Path(tmp), sys.argv[1])
