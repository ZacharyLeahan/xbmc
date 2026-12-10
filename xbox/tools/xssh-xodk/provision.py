from pathlib import Path
from cryptography.hazmat.primitives import hashes,serialization
from cryptography.hazmat.primitives.asymmetric import ec
import hmac
import argparse
parser=argparse.ArgumentParser(description="Encrypt an SSH identity for a specific Xbox.")
for option in ("device-public-key","identity","output"):
    parser.add_argument("--"+option,type=Path,required=True)
args=parser.parse_args()
d=args.output
d.mkdir(parents=True,exist_ok=True)
point=ec.EllipticCurvePublicKey.from_encoded_point(ec.SECP256R1(),args.device_public_key.read_bytes())
ephemeral=ec.generate_private_key(ec.SECP256R1())
password=hmac.digest(ephemeral.exchange(ec.ECDH(),point),b'Kodi ngrok provisioning v1','sha256').hex().encode()
identity=serialization.load_pem_private_key(args.identity.read_bytes(),None)
(d/'ngrok-peer.pub').write_bytes(ephemeral.public_key().public_bytes(serialization.Encoding.X962,serialization.PublicFormat.UncompressedPoint))
(d/'ngrok-identity.pem').write_bytes(identity.private_bytes(serialization.Encoding.PEM,serialization.PrivateFormat.TraditionalOpenSSL,serialization.BestAvailableEncryption(password)))
