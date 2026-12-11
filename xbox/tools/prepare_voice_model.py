"""Stage the pinned browser-only Play voice model in the packaged web interface."""
import hashlib
import shutil
import sys
import tempfile
from pathlib import Path
from urllib.request import urlopen

MODEL = "https://huggingface.co/Xenova/flan-t5-small/resolve/311454e83bc784267fd7eef5940ee854144abbec/"
TRANSFORMERS = "https://cdn.jsdelivr.net/npm/@xenova/transformers@2.17.2/"
ORT = "https://cdn.jsdelivr.net/npm/onnxruntime-web@1.14.0/dist/"
FILES = {
    "transformers.js": (TRANSFORMERS + "dist/transformers.min.js", "bcf7cf304e51f470ed59409622b9d6ffbad80dfcf5baf6a40c919e4b9c4ff812"),
    "apache-license.txt": (TRANSFORMERS + "LICENSE", "cfc7749b96f63bd31c3c42b5c471bf756814053e847c10f3eb003417bc523d30"),
    "runtime-license.txt": ("https://raw.githubusercontent.com/microsoft/onnxruntime/v1.14.0/LICENSE", "2f07c72751aed99790b8a4869cf2311df85a860b22ded05fa22803587a48922c"),
    "ort-wasm-simd.wasm": (ORT + "ort-wasm-simd.wasm", "9bd07bababc65f53d061f457233eeae501be7ceb8a2adb9eef52d87fe776d865"),
    "ort-wasm.wasm": (ORT + "ort-wasm.wasm", "bbdcb6b3c7d294577d806077630460be4e13ca35a345acb5e81188e9649fa74a"),
}
CHUNK_SIZE = 2 * 1024 * 1024
for name, digest in {
    "config.json": "a405fa336368f00e595e3a3f8f445e0318996f6d277008df11a577425a58e28d",
    "generation_config.json": "6a6163360ca1826ba86f43d38af8d46d960b14a43090b619a5604e0b0bbf896c",
    "tokenizer.json": "d7af4599a1914d04aaf44839418757f40ccca4c78033edeba369484978378335",
    "tokenizer_config.json": "8463612fde6595bf924e405f08192e1c58887e71332db2b9b287052dd3e180e1",
    "onnx/encoder_model_quantized.onnx": "968ce399b8dcdfd4c36833db51e9f78f327f7272ee9e2777fc2b3c8693208e90",
    "onnx/decoder_model_merged_quantized.onnx": "73e2e942503221d7844715a8d824f68d8a2e878483f1c923849c177f0c441df1",
}.items():
    FILES["flan/" + name] = MODEL + name, digest


def sha256(path):
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def prepare(directory, cache):
    for name, (url, digest) in FILES.items():
        weights = name.endswith(".onnx")
        target = (cache if weights else directory) / name
        if target.is_file() and sha256(target) == digest:
            if weights:
                split_weights(target, directory / name)
            continue
        target.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.NamedTemporaryFile(dir=target.parent, delete=False) as output:
            pending = Path(output.name)
        try:
            with urlopen(url, timeout=90) as source, pending.open("wb") as output:
                shutil.copyfileobj(source, output)
            if sha256(pending) != digest:
                raise ValueError(f"Unexpected SHA-256 for {name}")
            pending.replace(target)
            if weights:
                split_weights(target, directory / name)
        finally:
            pending.unlink(missing_ok=True)


def split_weights(target, destination):
    # Keep the verified original in the build cache, outside the deployable web tree.
    # Each HTTP response must finish within WebKit's resource timeout on a busy Xbox.
    destination.parent.mkdir(parents=True, exist_ok=True)
    with target.open("rb") as weights:
        for index, part in enumerate(iter(lambda: weights.read(CHUNK_SIZE), b"")):
            chunk = destination.with_suffix(f".{index:03}")
            if not chunk.exists() or chunk.read_bytes() != part:
                chunk.write_bytes(part)


if __name__ == "__main__":
    prepare(Path(sys.argv[1]), Path(sys.argv[2]))
