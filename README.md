<h1 align="center">⛩️ Adreno 618 Performance Module ⛩️</h1>
<p align="center">
  <img src="banner.png" alt="Qualcomm Banner" width="800"/>
</p>

---

# 📌 Overview

This module is designed for devices with an **Adreno 618** GPU. Its main objective is to maximize graphics performance and reduce system limitations.

It is optimized for users seeking extreme performance, especially in gaming and graphics-intensive tasks.

---

# ⚡ Features

## 🔥 GPU/CPU performance boost and throttling reduction

- 🚀 Direct adjustments to system parameters to improve efficiency and graphics throughput.
- 🧠 Improves CPU/GPU load management for greater FPS stability.
- 🌡️ Minimizes thermal and power-consumption limitations that affect sustained performance.
- 🎯 Better overall responsiveness, more stable FPS, and less stuttering.

## 🎭 Adreno 830 identity spoof (Zygisk)

- 🧩 OpenGL ES and Vulkan queries report an **Adreno 830** identity through Zygisk hooks in app processes only.
- 🧬 `/proc/cpuinfo` is bind-mounted to an SM8750-AB / Adreno 830-class profile, independent of the ROM.
- 🛡️ Both `libgsl.so` files are kept in `optional/libgsl/` and all other vendor GPU blobs in `optional/vendor_blobs/`. None of them are mounted over the ROM's own `/vendor` libraries: foreign GSL/HWC/Vulkan builds crash `system_server`, `bootanimation` and `hwcomposer` on 618 kernels.
- 🧬 `adreno_830_cpuinfo` is copied to `/data/local/tmp/` for apps that check there. `/proc/cpuinfo` is **not** replaced: Qualcomm HWC parses it at boot and aborts if the real SoC string is hidden.

---

# ✅ Compatibility

## 🎯 Supported GPU
- **Adreno 618**

## 📋 Supported processors (SoCs) and example devices

| Processor (SoC) | Platform / model | Example devices |
|---|---|---|
| Snapdragon 730 | SM7150-AA | Xiaomi Mi 9T / Redmi K20, Samsung Galaxy A71, Samsung Galaxy A80, Lenovo Tab P11 Pro (TB-J706F) |
| Snapdragon 730G | SM7150-AB | Google Pixel 4a, Xiaomi Mi Note 10 / Mi Note 10 Pro / Mi CC9 Pro, POCO X2, Xiaomi Redmi K30, Samsung Galaxy M51, Motorola One Fusion+ / Motorola One Hyper |
| Snapdragon 732G | SM7150-AC | Xiaomi Redmi Note 10 Pro / Pro Max (sweet), POCO X3 / POCO X3 NFC, Xiaomi Mi 11 Lite 4G, Motorola Moto G40 Fusion / Moto G60, Qualcomm QRD 732 (reference) |
| Snapdragon 720G | SM7125 | Xiaomi Redmi Note 9S / Note 9 Pro / Note 9 Pro Max, POCO M2 Pro, Realme 6 Pro / 7 Pro, Samsung Galaxy A52 / A72, Motorola Moto G Stylus (2021) |
| Snapdragon 7c | SC7180 | Chromebooks and Always Connected PC devices using SC7180 (Adreno 618) |
| Snapdragon 7c Gen 2 | SC7180P | Chromebooks and Always Connected PC devices using SC7180P (Adreno 618) |

> Note: The device list is not exhaustive. Any device using one of the SoCs above (Adreno 618) should be compatible. Confirm your SoC/GPU before flashing.

## 📱 Supported OS
- AOSP / HyperOS / MIUI (and other Android ROMs, depending on device support)

---

## ⚠️ Warnings

This module is focused on maximum performance, not energy efficiency.
It may increase:

- 🌡️ Temperature
- 🔋 Battery consumption
- ⚡ _DWYOR (DO WITH YOUR OWN RISK)_

---

## 💡 Recommendations

Use in conjunction with:

- Meta module 
- Kernel compatible with modifications
- Maintain temperature monitoring
- Hands and brain

---

## 🛠️ Support

- 👤 Author: [Llorens](https://t.me/Ll0rens)
- 💬 Group: [Miranda's Kernel](https://t.me/mir4ndSupport/49)

---

## 🏆 Credits

### 🧪 Testing Team
- @DeltaForce_120FPS
- @xalexlozanoo
- @zutto02
- @iban3z 
- @Lancit0
- @LaFlameA1
- @Jhonatanffd
- @KudoWIP