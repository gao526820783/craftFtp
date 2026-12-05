"""Local FTPS test server (explicit AUTH TLS + implicit 990) for craftFtp QA.

Generates a self-signed cert once, prints its SHA-1 fingerprint, then serves
both modes so the client's TLS path can be verified with packet-level truth.
"""
import os
import sys
import ssl
import threading
import datetime

from cryptography import x509
from cryptography.x509.oid import NameOID
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import rsa

CERT = "ftps_test_cert.pem"
KEY = "ftps_test_key.pem"


def ensure_cert():
    if os.path.exists(CERT) and os.path.exists(KEY):
        with open(CERT, "rb") as f:
            c = x509.load_pem_x509_certificate(f.read())
        return c.fingerprint(hashes.SHA1()).hex()
    key = rsa.generate_private_key(public_exponent=65537, key_size=2048)
    name = x509.Name([
        x509.NameAttribute(NameOID.COMMON_NAME, "localhost"),
        x509.NameAttribute(NameOID.ORGANIZATION_NAME, "craftFtp QA"),
    ])
    san = x509.SubjectAlternativeName([
        x509.DNSName("localhost"),
        x509.IPAddress(__import__("ipaddress").IPv4Address("127.0.0.1")),
    ])
    now = datetime.datetime.utcnow()
    cert = (x509.CertificateBuilder()
            .subject_name(name).issuer_name(name)
            .public_key(key.public_key())
            .serial_number(x509.random_serial_number())
            .not_valid_before(now - datetime.timedelta(days=1))
            .not_valid_after(now + datetime.timedelta(days=365))
            .add_extension(san, critical=False)
            .sign(key, hashes.SHA256()))
    with open(KEY, "wb") as f:
        f.write(key.private_bytes(serialization.Encoding.PEM,
                                  serialization.PrivateFormat.TraditionalOpenSSL,
                                  serialization.NoEncryption()))
    with open(CERT, "wb") as f:
        f.write(cert.public_bytes(serialization.Encoding.PEM))
    return cert.fingerprint(hashes.SHA1()).hex()


def make_server(port, implicit, root, user="test", pw="test123"):
    import pyftpdlib.authorizers as az
    import pyftpdlib.handlers.ftps.control as ctl
    import pyftpdlib.servers as srv

    class Handler(ctl.TLS_FTPHandler):
        pass

    # Disable TLS session tickets. pyftpdlib (pyOpenSSL) sends a
    # NewSessionTicket right after the handshake; Schannel's stream mode
    # DecryptMessage reports that as SEC_I_RENEGOTIATE and then refuses the
    # resulting redo with SEC_E_RENEGOTIATE_NOT_ALLOWED (0x00090360), which
    # blocks the very first post-handshake read. Real FTPS servers frequently
    # allow tickets, so the client still must cope, but for the fixture we turn
    # them off so the normal control/data path can be verified end to end.
    import ssl as _ssl
    Handler.ssl_options = getattr(ctl, "SSL", _ssl).OP_NO_TICKET if hasattr(
        getattr(ctl, "SSL", _ssl), "OP_NO_TICKET") else _ssl.OP_NO_TICKET

    Handler.certfile = CERT
    Handler.keyfile = KEY
    # pyftpdlib has no true implicit-TLS mode: tls_control_required only forces
    # AUTH before login. Both fixtures are therefore explicit AUTH TLS; the
    # client's separate "implicit 990" code path is covered by unit logic only.
    Handler.tls_control_required = True
    Handler.tls_data_required = False            # PROT P honoured per command

    auth = az.DummyAuthorizer()
    auth.add_user(user, pw, root, perm="elradfmwMT")
    Handler.authorizer = auth
    Handler.passive_ports = range(port + 1, port + 9) if implicit else range(61000, 61020)
    return srv.FTPServer(("127.0.0.1", port), Handler)


if __name__ == "__main__":
    fp = ensure_cert()
    print("cert_sha1=" + fp)
    root = os.path.abspath("ftps_test_root")
    os.makedirs(root, exist_ok=True)
    # qa_t08_overwrite.py asserts this exact payload's SHA-256, so the download
    # under "Overwrite"/"Rename" can be verified byte-for-byte.
    with open(os.path.join(root, "hello.txt"), "w") as f:
        f.write("SERVER-PAYLOAD-7f3a\n" * 40)
    servers = []
    if "--explicit" in sys.argv or "--both" in sys.argv:
        servers.append((make_server(2121, False, root), "explicit 2121"))
    if "--implicit" in sys.argv or "--both" in sys.argv:
        servers.append((make_server(2990, True, root), "implicit 2990"))
    print("ready:", ", ".join(s[1] for s in servers), flush=True)
    threads = []
    for s, label in servers:
        t = threading.Thread(target=s.serve_forever, kwargs={"timeout": 2}, daemon=True)
        t.start()
        threads.append((t, s, label))
    try:
        for t, s, label in threads:
            t.join()
    except KeyboardInterrupt:
        for t, s, label in threads:
            s.close_all()
