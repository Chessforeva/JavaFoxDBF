# FoxDBF (C / Python / Lua)

**Version: BETA 0.9**

A C port of the original Java FoxPro DBF library, with support for Python and Lua.  
Includes CDX writing, PACK, REINDEX, and ERASE.

> **Disclaimer:** Use at your own risk. This is experimental code and may damage FoxPro files. It is **not** a multi-user database engine — it is intended for single-user calculations (index, seek, count, sort).

---

## Download

- **Repository:** [https://github.com/Chessforeva/JavaFoxDBF](https://github.com/Chessforeva/JavaFoxDBF)
- **This folder:** [AI_vibecoded](https://github.com/Chessforeva/JavaFoxDBF/tree/master/AI_vibecoded)
- **Direct download (ZIP):** [https://github.com/Chessforeva/JavaFoxDBF/archive/refs/heads/master.zip](https://github.com/Chessforeva/JavaFoxDBF/archive/refs/heads/master.zip)

---

## What’s included

| File / Folder      | Description                                      |
|--------------------|--------------------------------------------------|
| `foxdbf.h`         | Main header (ported from Java + CDX write, PACK, REINDEX, ERASE) |
| `foxdbf.c`         | C implementation + sample code                   |
| `foxdbf.so`        | Pre-built shared library for Linux               |
| `foxdbf_py.c`      | Python binding source                            |
| `Win64/`           | Windows 64-bit DLL + Python/Lua samples          |
| `changes.txt`      | Notes about differences vs. the original Java version |

---

## Usage

### 1. C

`foxdbf.c` contains sample code. Include `foxdbf.h` and link against the library.

### 2. Python (Linux)

Use the provided `foxdbf.so` library.

**Quick test on Google Colab:**  
[Open Colab notebook](https://colab.research.google.com/drive/15Y2onxS3MYCHEelwxPvcvMtrvhZQUISj?usp=sharing)

### 3. Windows (64-bit)

1. Open the `Win64` folder.
2. Run the `.bat` files for ready-made Python and Lua samples:
   - `pythonsamples.bat`
   - `luasamples.bat`
3. stresstest.py - extended testing made by AI

The folder contains:
- `foxdbf.dll`
- Python and Lua sample scripts
- LuaJIT runtime

---

## Notes

- This is a pure “vibecoded” port of the original Java project (various AIs were used).
- Several behavioural differences and fixes compared to the Java version are documented in `changes.txt`.
- Not intended as a full multi-user database replacement.

---

**BETA 0.9** — Experimental. Use with care.