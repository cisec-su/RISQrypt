# RISQrypt  
**Fast, Secure and Agile HW/SW Co-Design for Post-Quantum Cryptography**

RISQrypt is a hardware/software co-design framework targeting efficient implementations of post-quantum cryptographic (PQC) algorithms with masking.

---

## 🚀 Supported Algorithms

- CRYSTALS-Kyber (ML-KEM)
- CRYSTALS-Dilithium (ML-DSA)
- PASTA-3 (Transciphering algorithm for Fully Homomorphic Encryption)
- Rubato (Transciphering algorithm for Fully Homomorphic Encryption)
- Kreyvium (Transciphering algorithm for Fully Homomorphic Encryption)

## 🚀 Coming Soon
- SPHINCS+ (SLH-DSA)
- Falcon (FN-DSA)

---

## 🛠 FPGA Programming

RISQrypt targets the **Nexys A7-100T FPGA** board.

### 1️⃣ Generate Bitstream (Vivado)

Run synthesis and implementation in Vivado:
```bash
./vivado/scripts/program.sh -g
```
The generated bitstream should be:

```
vivado/risqrypt.runs/impl_1/fpga_top.bit
```

### 2️⃣ Program FPGA

Use `Vivado` or `openFPGALoader` to flash the bitstream.

Vivado:
```bash
./vivado/scripts/program.sh -p
```
openFPGALoader:
```bash
openFPGALoader -b nexys_a7_100 vivado/risqrypt.runs/impl_1/fpga_top.bit
```

Make sure:
- The board is connected via USB-JTAG
- `openFPGALoader` is installed
- You have permission to access USB devices

---

## 🧪 Running Tests

All firmware is built using `make` and uploaded via UART using the RISQrypt bootloader.

---

### 🔐 Kyber Test

```bash
cd fw/test/kyber_test
make
cd ../../../
python3 sdk/toolchain/bootloader.py -f fw/test/kyber_test/kyber_test
```

---

### ✍️ Dilithium Test

```bash
cd fw/test/dilithium_test
make
cd ../../../
python3 sdk/toolchain/bootloader.py -f fw/test/dilithium_test/dilithium_test
```

### 🔐 Pasta Test

```bash
cd fw/test/pasta_test
make
cd ../../../
python3 sdk/toolchain/bootloader.py -f fw/test/pasta_test/pasta_test
```

---

### 🔐 Rubato Test

Rubato has two implementations:
- **HW/SW co-design** (`fw/src/rubato`): uses the NTT-Lite accelerator
- **Software only** (`fw/src/rubato_sw`)

Pick the parameter set (`PARAM_80_S`, `PARAM_80_L`, `PARAM_128_S`, `PARAM_128_L`)
and XOF (`XOF_SHAKE128`, `XOF_SHAKE256`) in the `params.h` of each implementation.
`fw/src/rubato_sw/params.h` also supports `PARAM_80_M` and `PARAM_128_M`.

HW/SW co-design:
```bash
cd fw/test/rubato_test
make
cd ../../../
python3 sdk/toolchain/bootloader.py -f fw/test/rubato_test/rubato_test
```

Software only:
```bash
cd fw/test/rubato_sw_test
make
cd ../../../
python3 sdk/toolchain/bootloader.py -f fw/test/rubato_sw_test/rubato_sw_test
```

To build and run every parameter set and XOF combination in one go,
use `run_all_configs.sh`. It restores `params.h` when it finishes and writes
its results to `logs/run_all_configs.summary`:
```bash
cd fw/test/rubato_test            # or fw/test/rubato_sw_test
PORT=/dev/ttyUSB1 ./run_all_configs.sh
```

---

### 🔐 Kreyvium Test

Kreyvium has two implementations:
- **HW/SW co-design** (`fw/src/kreyvium`): uses the X2X accelerator, the bitstream must be
  generated with `ENABLE_TRANSCIPHER = 1` in `processor/risqrypt_top.sv`
- **Software only** (`fw/src/kreyvium_sw`)

HW/SW co-design:
```bash
cd fw/test/kreyvium_test
make
cd ../../../
python3 sdk/toolchain/bootloader.py -f fw/test/kreyvium_test/kreyvium_test
```

Software only:
```bash
cd fw/test/kreyvium_sw_test
make
cd ../../../
python3 sdk/toolchain/bootloader.py -f fw/test/kreyvium_sw_test/kreyvium_sw_test
```

---

## ⏱ Benchmarking

Performance benchmarks measure execution time of cryptographic operations.

---

### 📊 Kyber Time Benchmark

```bash
cd fw/benchmark/time_perf/kyber_time_perf
make
cd ../../../../
python3 sdk/toolchain/bootloader.py -f fw/benchmark/time_perf/kyber_time_perf/kyber_time_perf
```

---

### 📊 Dilithium Time Benchmark

```bash
cd fw/benchmark/time_perf/dilithium_time_perf
make
cd ../../../../
python3 sdk/toolchain/bootloader.py -f fw/benchmark/time_perf/dilithium_time_perf/dilithium_time_perf
```

---

### 📊 Pasta Time Benchmark

```bash
cd fw/benchmark/time_perf/pasta_time_perf
make
cd ../../../../
python3 sdk/toolchain/bootloader.py -f fw/benchmark/time_perf/pasta_time_perf/pasta_time_perf
```

---

### 📊 Rubato Time Benchmark

Measures key generation, unmasked and masked encryption, each Rubato layer
and the XOF. The parameter set is taken from `fw/src/rubato/params.h`.

```bash
cd fw/benchmark/time_perf/rubato_time_perf
make
cd ../../../../
python3 sdk/toolchain/bootloader.py -f fw/benchmark/time_perf/rubato_time_perf/rubato_time_perf
```

---

### 📊 Kreyvium Time Benchmark

```bash
cd fw/benchmark/time_perf/kreyvium_time_perf
make
cd ../../../../
python3 sdk/toolchain/bootloader.py -f fw/benchmark/time_perf/kreyvium_time_perf/kreyvium_time_perf
```

## 👤

For any questions: Tolun Tosun (toluntosun@sabanciuniv.edu)
