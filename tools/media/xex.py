# Decrypts an Xbox 360 game's default.xex in memory, so make_live.py can take the file as it is on
# the disc or in the Games on Demand folder (no xextool step). The result is what
# `xextool -e u` writes: the same file with its PE image decrypted; compression is left as it is.
#
# XEX2 encryption: the security info holds the file's AES key, itself encrypted with the console's
# retail key (the same public key emulators such as Xenia use); the image after the headers is
# AES-128-CBC with a zero IV under that file key. AES comes from Windows (bcrypt.dll), or from the
# `cryptography` package where that is installed.
import ctypes
import struct

RETAIL_KEY = bytes.fromhex('20B185A59D28FDC340583FBB0896BF91')
DEVKIT_KEY = bytes(16)
FORMAT_INFO = 0x000003FF     # optional header: encryption type (0 none, 1 normal), compression type
SEC_FILE_KEY = 0x150         # the file's encrypted AES key, in the security info


def _aes_decrypt_bcrypt(key, data, cbc):
	bc = ctypes.WinDLL('bcrypt')
	p, u32, buf = ctypes.c_void_p, ctypes.c_ulong, ctypes.c_char_p
	bc.BCryptOpenAlgorithmProvider.argtypes = [ctypes.POINTER(p), ctypes.c_wchar_p, ctypes.c_wchar_p, u32]
	bc.BCryptSetProperty.argtypes = [p, ctypes.c_wchar_p, p, u32, u32]
	bc.BCryptGenerateSymmetricKey.argtypes = [p, ctypes.POINTER(p), p, u32, buf, u32, u32]
	bc.BCryptDecrypt.argtypes = [p, buf, u32, p, p, u32, p, u32, ctypes.POINTER(u32), u32]
	bc.BCryptDestroyKey.argtypes = [p]
	bc.BCryptCloseAlgorithmProvider.argtypes = [p, u32]
	for f in ('BCryptOpenAlgorithmProvider', 'BCryptSetProperty', 'BCryptGenerateSymmetricKey', 'BCryptDecrypt'):
		getattr(bc, f).restype = ctypes.c_long

	def ok(status, what):
		if status != 0:
			raise OSError(f'{what} failed (NTSTATUS 0x{status & 0xFFFFFFFF:08x})')

	alg, hkey = p(), p()
	ok(bc.BCryptOpenAlgorithmProvider(ctypes.byref(alg), 'AES', None, 0), 'BCryptOpenAlgorithmProvider')
	try:
		mode = ctypes.create_unicode_buffer('ChainingModeCBC' if cbc else 'ChainingModeECB')
		ok(bc.BCryptSetProperty(alg, 'ChainingMode', ctypes.cast(mode, p), ctypes.sizeof(mode), 0), 'BCryptSetProperty')
		ok(bc.BCryptGenerateSymmetricKey(alg, ctypes.byref(hkey), None, 0, key, len(key), 0), 'BCryptGenerateSymmetricKey')
		try:
			out = ctypes.create_string_buffer(len(data))
			iv = ctypes.create_string_buffer(16)
			got = u32()
			ok(bc.BCryptDecrypt(hkey, data, len(data), None, ctypes.cast(iv, p) if cbc else None, 16 if cbc else 0,
			                    ctypes.cast(out, p), len(data), ctypes.byref(got), 0), 'BCryptDecrypt')
			return out.raw[:got.value]
		finally:
			bc.BCryptDestroyKey(hkey)
	finally:
		bc.BCryptCloseAlgorithmProvider(alg, 0)


def _aes_decrypt(key, data, cbc):
	try:
		return _aes_decrypt_bcrypt(key, data, cbc)
	except (AttributeError, OSError) as e:   # no bcrypt.dll (not Windows): try the cryptography package
		try:
			from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes
		except ImportError:
			raise RuntimeError(f'no AES available to decrypt the xex ({e}); decrypt it with xextool instead') from None
		d = Cipher(algorithms.AES(key), modes.CBC(bytes(16)) if cbc else modes.ECB()).decryptor()
		return d.update(data) + d.finalize()


def format_info(xex):
	"""(offset of the file format info, encryption type, compression type) of an XEX2 file."""
	if xex[:4] != b'XEX2':
		raise ValueError('not an Xbox 360 executable (no XEX2 header)')
	count = struct.unpack_from('>I', xex, 0x14)[0]
	for i in range(count):
		key, value = struct.unpack_from('>II', xex, 0x18 + 8 * i)
		if key == FORMAT_INFO:
			_, enc, comp = struct.unpack_from('>IHH', xex, value)
			return value, enc, comp
	raise ValueError('the xex has no file format header')


def decrypt(xex):
	"""The xex with its image decrypted (the input itself when it isn't encrypted)."""
	at, enc, comp = format_info(xex)
	if enc == 0:
		return xex
	if enc != 1:
		raise ValueError(f'unknown xex encryption type {enc}')
	pe_at, sec_at = struct.unpack_from('>I', xex, 0x08)[0], struct.unpack_from('>I', xex, 0x10)[0]
	body = xex[pe_at:]
	body = body[:len(body) - len(body) % 16]
	for console_key in (RETAIL_KEY, DEVKIT_KEY):
		file_key = _aes_decrypt(console_key, xex[sec_at + SEC_FILE_KEY:sec_at + SEC_FILE_KEY + 16], cbc=False)
		# an uncompressed or basic-compressed image starts with its PE header; check that on one block
		if comp in (0, 1) and _aes_decrypt(file_key, body[:16], cbc=True)[:2] != b'MZ':
			continue
		image = _aes_decrypt(file_key, body, cbc=True)
		out = bytearray(xex[:pe_at] + image + xex[pe_at + len(body):])
		struct.pack_into('>H', out, at + 4, 0)   # now unencrypted, as xextool -e u marks it
		return bytes(out)
	raise ValueError('the xex could not be decrypted (not a retail or devkit build?)')


def load(path):
	"""A decrypted copy of the xex at `path`."""
	with open(path, 'rb') as f:
		return decrypt(f.read())
