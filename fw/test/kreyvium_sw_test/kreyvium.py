################################################################
## Author    : Ahmet MALAL
## Project   : Python Implementation of Kreyvium Algorithm 
## Date      : 01.12.2026
################################################################

from collections import deque


_allbytes = {"%02X" % i: i for i in range(256)}


def hex_to_bytes(s):
    return [_allbytes[s[i:i + 2].upper()] for i in range(0, len(s), 2)]


def hex_to_bits(s):
    # MSB-first: bit 0 of the stream is the most significant bit of byte 0.
    return [(byte >> (7 - bit)) & 1
            for byte in hex_to_bytes(s)
            for bit in range(8)]


def bits_to_hex(bits):
    return "".join(
        "%02X" % sum(bits[i + j] << (7 - j) for j in range(8))
        for i in range(0, len(bits), 8)
    )


class Kreyvium:
    """128-bit key/IV Kreyvium stream cipher described in the paper."""

    def __init__(self, key, iv):
        if len(key) != 128:
            raise ValueError("Kreyvium key must contain exactly 128 bits")
        if len(iv) != 128:
            raise ValueError("Kreyvium IV must contain exactly 128 bits")

        self.key = list(map(int, key))
        self.iv = list(map(int, iv))
        self.counter = 0

        # Three original Trivium registers plus two independent K* / IV* registers.
        register_a = self.key[:93]
        register_b = self.iv[:84]
        register_c = self.iv[84:128] + ([1] * 66) + [0]
        self.state = list(register_a + register_b + register_c)

        # In the paper, K*127,...,K*0 is initialized as K0,...,K127.
        # Thus index 127 is the output K*0, matching the algorithm's notation.
        self.key_star = list(reversed(self.key))
        self.iv_star = list(reversed(self.iv))

        if len(self.state) != 288:
            raise RuntimeError("Invalid Kreyvium state size")

        # 1152 initialization rounds; no keystream is produced.
        for _ in range(1152):
            self._update()

    def keystream(self):
        while self.counter < 2**64:
            self.counter += 1
            yield self._update()

    def encrypt(self, message):
        if isinstance(message, str):
            message = bytearray(message, "utf8")
        elif not isinstance(message, (bytes, bytearray, list, tuple)):
            raise TypeError("message must be text or a byte-like object")

        keystream = iter(self.keystream())
        cipher = []
        for byte in message:
            key_byte = sum(next(keystream) << (7 - bit) for bit in range(8))
            cipher_byte = byte ^ key_byte
            cipher.extend((cipher_byte >> (7 - bit)) & 1 for bit in range(8))
        return cipher

    def decrypt(self, cipher):
        if len(cipher) % 8:
            raise ValueError("ciphertext bit length must be divisible by 8")

        keystream = iter(self.keystream())
        plain = bytearray()
        for i in range(0, len(cipher), 8):
            cipher_byte = sum(cipher[i + bit] << (7 - bit) for bit in range(8))
            key_byte = sum(next(keystream) << (7 - bit) for bit in range(8))
            plain.append(cipher_byte ^ key_byte)

        return plain.decode("utf8")

    def _update(self):
        old = self.state

        t1 = old[65] ^ old[92]
        t2 = old[161] ^ old[176]
        t3 = old[242] ^ old[287] ^ self.key_star[127]

        output = t1 ^ t2 ^ t3

        t1 = t1 ^ (old[90] & old[91]) ^ old[170] ^ self.iv_star[127]
        t2 = t2 ^ (old[174] & old[175]) ^ old[263]
        t3 = t3 ^ (old[285] & old[286]) ^ old[68]

        key_feedback = self.key_star[127]
        iv_feedback = self.iv_star[127]

        register_a = [t3] + old[0:92]
        register_b = [t1] + old[93:176]
        register_c = [t2] + old[177:287]
        self.state = register_a + register_b + register_c

        self.key_star = [key_feedback] + self.key_star[:-1]
        self.iv_star = [iv_feedback] + self.iv_star[:-1]

        return output


def main():
    # Reference test vector from the authors' code:
    # https://github.com/renaud1239/Kreyvium (kreyvium.dat / kreyvium.out)
    # Bits are given in K0..K127 / IV0..IV127 order.
    # KEY = hex_to_bits("55555555555555555555555555555555")  # 0 1 0 1 ...
    # IV = hex_to_bits("11111111111111111111111111111111")   # 0 0 0 1 ...
    KEY = hex_to_bits("000102030405060708090A0B0C0D0E0F")  # 0 1 0 1 ...
    IV = hex_to_bits("101112131415161718191A1B1C1D1E1F")   # 0 0 0 1 ...
    # 46 reference keystream bits as MSB-first hex (last 2 bits are padding).
    EXPECTED = hex_to_bits("4A6903F32128")[:46]

    keystream = Kreyvium(KEY, IV).keystream()
    output = [next(keystream) for _ in range(len(EXPECTED))]

    # Hex is MSB-first per byte; the 46 bits are zero-padded to 48 for display.
    pad = [0] * (-len(EXPECTED) % 8)
    print("Key:     ", bits_to_hex(KEY))
    print("IV:      ", bits_to_hex(IV))
    print("Expected:", bits_to_hex(EXPECTED + pad))
    print("Output:  ", bits_to_hex(output + pad))
    print("Test vector:", "PASS" if output == EXPECTED else "FAIL")

    # Encrypt/decrypt round trip with the same key/IV.
    cipher = Kreyvium(KEY, IV).encrypt("hello")
    print("Encoded:", bits_to_hex(cipher))
    print("Decoded:", Kreyvium(KEY, IV).decrypt(cipher))


if __name__ == "__main__":
    main()