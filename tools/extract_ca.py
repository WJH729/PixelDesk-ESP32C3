"""Build the HTTPS trust header from Mozilla's certifi CA bundle (no private keys)."""
from pathlib import Path
import certifi
from cryptography import x509
from cryptography.x509.oid import NameOID

names = {'ISRG Root X1', 'ISRG Root X2', 'GTS Root R1', 'GTS Root R2', 'GTS Root R3', 'GTS Root R4',
         'DigiCert Global Root CA', 'DigiCert Global Root G2', 'DigiCert Global Root G3'}
bundle = Path(certifi.where()).read_bytes()
selected = []
for part in bundle.split(b'-----END CERTIFICATE-----'):
    start = part.find(b'-----BEGIN CERTIFICATE-----')
    if start < 0:
        continue
    pem = part[start:] + b'-----END CERTIFICATE-----\n'
    cert = x509.load_pem_x509_certificate(pem)
    cn = cert.subject.get_attributes_for_oid(NameOID.COMMON_NAME)
    if cn and cn[0].value in names:
        selected.append(pem.decode('ascii'))
        print(cn[0].value)
assert len(selected) == len(names), 'CA bundle missing expected roots'
dest = Path(__file__).resolve().parents[1] / 'include/WeatherCA.h'
dest.write_text('#pragma once\n// Public root certificates from the Mozilla/certifi trust store.\n'
                '// Verify HTTPS; no setInsecure() fallback.\n'
                'static const char WEATHER_ROOT_CA[] = R"CERT(\n' + ''.join(selected) + ')CERT";\n', encoding='ascii')
