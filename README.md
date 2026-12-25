# office-on-wine

**ภาษาไทย** | [English](#english)

ทำให้ Microsoft 365 ตัวจริงใช้งานได้บน Linux ผ่าน Wine และ Bottles โดยไม่ใช้ Windows VM
เริ่มที่ Word ก่อน แล้วค่อย Excel และ PowerPoint

> **โปรเจกต์ทดลอง** ติดตั้งและเปิด Word ได้แล้ว แต่ Word ยังแครช อย่าใช้กับงานสำคัญ
> โปรเจกต์นี้ไม่เกี่ยวข้องกับ Microsoft, Bottles, Soda หรือ Wine และไม่ได้รับการรับรองจากโครงการเหล่านั้น

ผลทดสอบล่าสุดอยู่ที่ [docs/status.md](docs/status.md)

## ต้องมีอะไรบ้าง

- Linux แบบ x86_64 (เป้าหมายหลักคือ Ubuntu) และ session แบบกราฟิก
- ที่ว่างบนไดรฟ์ Linux ราว 30 GB และ RAM 8 GB ขึ้นไป (ค่าประมาณของโปรเจกต์นี้)
- ไลเซนส์ Microsoft 365 ของคุณเอง ที่รวมสิทธิ์ติดตั้งแอปเดสก์ท็อป

ตัวติดตั้งใน Bottles มีเฉพาะ **Business** และ **Enterprise**
แผน Personal ติดตั้งสำเร็จแล้วบนเครื่องทดสอบ แต่ยังไม่ได้เขียนขั้นตอนไว้ที่นี่

## วิธีติดตั้ง

ดาวน์โหลดโปรเจกต์

```bash
git clone https://github.com/patchon-t/OfficeM.git
```

```bash
cd OfficeM
```

ตรวจเครื่องก่อน คำสั่งนี้ไม่ติดตั้งหรือแก้ไขอะไร

```bash
./install.sh --check
```

ติดตั้ง cpak และ Bottles

```bash
./install.sh
```

สคริปต์จะแสดงแผนและถามก่อนทำ ไม่เรียก `sudo` เอง
แต่ `cpak system setup` ต้องใช้สิทธิ์ผู้ดูแล จึงถามแยกอีกครั้ง

จากนั้นทำต่อเองใน Bottles:

1. Preferences > Advanced > เปิด **Pre-Release**
2. Runners > ติดตั้ง `soda-11.0-39-experimental` หรือรุ่นใหม่กว่า
3. สร้าง bottle แบบ **Software** ด้วย runner นั้น
4. เปิด bottle > Programs > Microsoft > เลือก Business หรือ Enterprise ให้ตรงกับไลเซนส์
5. เปิด Word แล้วล็อกอินด้วยบัญชีของคุณ

ไฟล์ Office ดาวน์โหลดจาก Microsoft โดยตรง repo นี้ไม่มีไฟล์ Office หรือฟอนต์

## เอกสาร

| ไฟล์ | เนื้อหา |
|---|---|
| [docs/status.md](docs/status.md) | อะไรทดสอบแล้ว ผลเป็นอย่างไร |
| [docs/test-plan.md](docs/test-plan.md) | วิธีทดสอบ Word ทีละข้อ |
| [docs/fixes.md](docs/fixes.md) | ปัญหาที่รู้และวิธีแก้ที่น่าลอง |
| [docs/runner.md](docs/runner.md) | ติดตั้ง Wine ที่โปรเจกต์นี้สร้าง และวิธีย้อนกลับ |
| [docs/csi-crash.md](docs/csi-crash.md) | เก็บข้อมูลเมื่อ Word แครชใน csi.dll |
| [docs/handoff.md](docs/handoff.md) | งานที่ทำแล้วและจุดเริ่มของคนถัดไป |

## สัญญาอนุญาตและเครดิต

LGPL-2.1 ดู [LICENSE](LICENSE) ข้อมูลในโปรเจกต์นี้มาจากงานของ
[Bottles และ Soda](https://github.com/bottlesdevs), [cpak](https://github.com/containerpak/cpak),
[office-bringup](https://github.com/mouthmantra/office-bringup),
[office365_flake](https://github.com/Tombert/office365_flake) และ [Wine](https://www.winehq.org)
runner สร้างจากซอร์สของ office-bringup (LGPL-2.1) และแพตช์ใน `patches/` แก้ซอร์สของ Wine จากที่นั่น
ซึ่งส่วน Windows.UI.Composition เขียนโดย Mirko Brombin

---

## English

Running the real Microsoft 365 desktop apps on Linux through Wine and Bottles, without a
Windows VM. Word first, then Excel and PowerPoint.

> **Experimental.** Word installs and opens, but still crashes. Don't rely on it.
> Not affiliated with or endorsed by Microsoft, Bottles, Soda or Wine.

Current results: [docs/status.md](docs/status.md) (the documents are in Thai).

**You need:** x86_64 Linux (Ubuntu is the main target), about 30 GB free on a Linux
filesystem and 8 GB of RAM (our estimates), and your own Microsoft 365 licence that includes
the desktop apps. Bottles has installers for **Business** and **Enterprise** only;
a Personal plan was installed on the test machine, but the steps aren't written down here yet.
The project's own Wine build is described in [docs/runner.md](docs/runner.md); it is untested with Office.

Get the project:

```bash
git clone https://github.com/patchon-t/OfficeM.git
```

```bash
cd OfficeM
```

Check your machine without installing or changing anything:

```bash
./install.sh --check
```

Install cpak and Bottles:

```bash
./install.sh
```

The script shows its plan and asks first. It never calls `sudo` itself; `cpak system setup`
needs administrator rights, so it asks separately before that step.

Then, in Bottles:

1. Preferences > Advanced > turn on **Pre-Release**.
2. Runners > install `soda-11.0-39-experimental` or newer.
3. Create a **Software** bottle with that runner.
4. Open the bottle > Programs > Microsoft > choose Business or Enterprise to match your licence.
5. Start Word and sign in with your own account.

Office is downloaded from Microsoft. This repository contains no Office files or fonts.

**License:** LGPL-2.1, see [LICENSE](LICENSE). Credits are listed in the Thai section above.
The runner is built from office-bringup (LGPL-2.1), and `patches/` modifies its Wine source.
