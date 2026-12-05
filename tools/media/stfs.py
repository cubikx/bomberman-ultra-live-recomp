# Read files out of an Xbox 360 STFS package (LIVE, PIRS or CON), such as the Xbox Live Arcade
# package a game is installed as (Content\0000000000000000\<title ID>\000D0000\<name>). The
# files are stored as they are: reading them needs no keys.
# usage: python -I stfs.py <package> [<out folder>]   lists the files, or extracts them all
import os
import struct
import sys

MAGICS = (b'LIVE', b'PIRS', b'CON ')
BLOCK = 0x1000
PER_TABLE = (170, 170 * 170, 170 * 170 * 170)   # blocks one hash table level covers


def is_package(path):
	try:
		with open(path, 'rb') as f:
			return f.read(4) in MAGICS
	except OSError:
		return False


class Package:
	def __init__(self, path):
		self.f = open(path, 'rb')
		h = self.f.read(0x971A)
		if h[:4] not in MAGICS:
			raise ValueError('not an Xbox 360 package (LIVE, PIRS or CON)')
		self.header_size, self.content_type = struct.unpack('>II', h[0x340:0x348])
		self.title_id = h[0x360:0x364].hex().upper()
		self.display_name = h[0x411:0x491].decode('utf-16-be', 'ignore').split('\0')[0]
		vd = h[0x379:0x379 + 0x24]
		if vd[0] != 0x24:
			raise ValueError('not an STFS package (an SVOD package, like a Games on Demand title?)')
		# Read-only packages keep one copy of each hash table, others two.
		self.shift = 0 if (((self.header_size + 0xFFF) & 0xB000) == 0xB000 or vd[2] & 1) else 1
		self.base = (self.header_size + 0xFFF) & ~0xFFF
		table_blocks = struct.unpack('<H', vd[3:5])[0]
		table_start = int.from_bytes(vd[5:8], 'little')
		self.files = {}   # path with / -> (start block, size)
		entries = []
		raw = self._read_blocks(table_start, table_blocks, contiguous=False)
		for i in range(0, len(raw), 0x40):
			e = raw[i:i + 0x40]
			n = e[0x28] & 0x3F
			if n == 0:
				break
			entries.append((e[:n].decode('ascii', 'replace'), e[0x28], int.from_bytes(e[0x29:0x2C], 'little'),
			                int.from_bytes(e[0x2F:0x32], 'little'), struct.unpack('>h', e[0x32:0x34])[0],
			                struct.unpack('>I', e[0x34:0x38])[0]))

		def path_of(i):
			name, _, _, _, parent, _ = entries[i]
			return name if parent < 0 or parent >= len(entries) else path_of(parent) + '/' + name

		for i, (name, flags, blocks, start, parent, size) in enumerate(entries):
			if flags & 0x80:
				continue   # folder
			self.files[path_of(i)] = (start, size, blocks, bool(flags & 0x40))

	def _offset(self, block):
		b = block
		for n in PER_TABLE:
			b += ((block + n) // n) << self.shift
			if block < n:
				break
		return self.base + (b << 12)

	def _hash_entry(self, block):
		# The level-0 hash table entry of a block: its next block in the file. Only read-only
		# packages (one table copy) are read here; files are contiguous in the others we know of.
		if self.shift:
			raise ValueError('a fragmented file in a writable package is not supported')
		n = (block // 170) * 171
		if block >= 170:
			n += (block // 28900 + 1)
			if block >= 28900:
				n += 1
		self.f.seek(self.base + (n << 12) + (block % 170) * 0x18)
		e = self.f.read(0x18)
		return int.from_bytes(e[0x15:0x18], 'big')

	def _read_blocks(self, start, count, contiguous):
		out = bytearray()
		b = start
		for i in range(count):
			self.f.seek(self._offset(b))
			out += self.f.read(BLOCK)
			if i + 1 < count:
				b = b + 1 if contiguous else self._hash_entry(b)
		return bytes(out)

	def read(self, name):
		key = next((k for k in self.files if k.lower() == name.replace('\\', '/').lower()), None)
		if key is None:
			raise KeyError(name)
		start, size, blocks, contiguous = self.files[key]
		return self._read_blocks(start, (size + BLOCK - 1) // BLOCK, contiguous)[:size]

	def extract(self, name, dest):
		os.makedirs(os.path.dirname(dest) or '.', exist_ok=True)
		with open(dest, 'wb') as f:
			f.write(self.read(name))

	def close(self):
		self.f.close()


def main():
	if len(sys.argv) < 2:
		sys.exit(__doc__ or 'usage: stfs.py <package> [<out folder>]')
	p = Package(sys.argv[1])
	print(f'{p.display_name} ({p.title_id}), content type {p.content_type:08X}')
	for name, (start, size, _, _) in sorted(p.files.items()):
		print(f'{size:10}  {name}')
		if len(sys.argv) > 2:
			p.extract(name, os.path.join(sys.argv[2], *name.split('/')))


if __name__ == '__main__':
	main()
