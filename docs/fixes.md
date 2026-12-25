# ปัญหาและวิธีแก้

หัวข้อ "ผลจากเครื่องจริง" คือสิ่งที่ผู้ใช้ลองแล้ว ข้ออื่นเป็นแนวทางจากแหล่งอื่นหรือการอ่านซอร์ส
เมื่อทดสอบแล้วให้ระบุรุ่น ผล และรหัสข้อใน [test-plan.md](test-plan.md)

ลองทีละอย่าง สำรอง bottle ก่อน และแพตช์ Wine เป็นทางเลือกสุดท้าย

## ผลจากเครื่องจริง

Bottles 67.12 Flatpak, `soda-11.0-39-experimental`, DXVK 3.1.1, Office 16.0.20326.20498

| อาการ | สถานะ |
|---|---|
| Word ค้างหลังติดตั้ง | หายหลังตั้ง `EnableWinCompBackEnd\_all=0` พร้อมปิดแอนิเมชัน ภายหลังเปิดแอนิเมชันกลับ |
| Word ค้างเมื่อเปิดคู่ Excel | `flatpak run` แต่ละครั้งแยก PID namespace แต่ใช้ wineserver เดียวกัน ให้ทุกแอปอยู่ใน sandbox เดียว ลอง 1 รอบไม่ค้าง |
| Word แครชใน `csi.dll` | **ยังไม่แก้** ดู [csi-crash.md](csi-crash.md) |
| Word ปิดเองใน 8-23 วินาที หรือค้าง กับ runner `office-on-wine` | แก้ในแพตช์ 0002, 0003 และ 0006 **ยังไม่ได้ลองกับ Word** ดู [word-crash.md](word-crash.md) |
| จุดดำหลังสลับหน้าต่าง และ Overview ไม่มีภาพ | **ยังไม่ได้ลองวิธีแก้** คาดว่าแพตช์ `winex11-office-layered-children` ของ office-bringup ช่วยได้ ดู [runner.md](runner.md) |
| ริบบอนหรือตารางของ Excel ดำตอนเพิ่งเปิดหรือกลับมาจากแอปอื่น จนกว่าจะขยับหรือเอาเมาส์ไปชี้ | แพตช์ 0008 ผู้ใช้รายงานว่าใช้งานได้แล้ว (25 ธ.ค. 2026) ดูด้านล่าง |
| หน้าต่างขาวทั้งบาน | เกิดจาก `DisableHardwareAcceleration=1` เพราะ Office ขอ WARP ซึ่ง DXVK ไม่รองรับ **อย่าตั้งค่านี้** |
| ตัวหนังสือไม่ชัด | คาดว่า Segoe UI ที่คัดลอกเข้าไปแทน Selawik เอาออกแล้ว รอยืนยัน |
| เส้นบางเส้นหาย | **ยังไม่แก้** ปิด DXVK แล้วไม่ช่วย |
| ไม่มีแอนิเมชัน | ปรับ registry ไม่ช่วย ดูแพตช์ 0001 ด้านล่าง ยังไม่ได้ลองกับ Office |

ในหน้านี้ `<bottle>` คือชื่อ bottle ของคุณ คำสั่งตั้ง registry ใช้ `bottles-cli` ผ่าน cpak

## ไม่เห็นเคอร์เซอร์ เมนูเพี้ยน หรือพิมพ์หน่วง หลังเปิดใช้ไลเซนส์

แหล่ง: [office-bringup findings](https://github.com/mouthmantra/office-bringup/blob/main/docs/findings.md)
Office ที่มีไลเซนส์แล้วเปลี่ยนไปวาดผ่าน Windows.UI.Composition ซึ่ง Soda ทำไว้ไม่ครบ
ค่านี้ทำให้กลับไปใช้ Direct3D ผู้เขียนทดสอบกับ Wine ที่ build เอง ไม่ใช่ Soda ล้วน

```bash
cpak run github.com/bottlesdevs/bottles bottles-cli reg add -b "<bottle>" -k 'HKEY_CURRENT_USER\Software\Microsoft\Office\16.0\Common\Graphics\EnableWinCompBackEnd' -v _all -d 0 -t REG_DWORD
```

## พิมพ์หน่วงหรือแป้นไทยผิด (X11/XWayland)

ถ้าสลับภาษาด้วย fcitx5 หรือ ibus การตั้ง `UseXIM=N` (ซึ่ง `bottles-setup.sh` ตั้งให้) ตัด Office ออกจากตัวสลับภาษา
ผู้ใช้รายงานว่าปุ่ม ` สลับเป็นไทยไม่ได้ใน Excel เปลี่ยนเป็น `UseXIM=Y` แล้วสลับภาษาได้ (25 ธ.ค. 2026, fcitx5 บน KDE Wayland)
ยังไม่ได้ทดสอบว่าพิมพ์นาน ๆ แล้วหน่วงหรือไม่

แหล่งเดียวกัน ปิด XIM เพื่อไม่ให้ทุกปุ่มวิ่งผ่าน ibus/fcitx
แป้นไทยเป็น layout ของ XKB ไม่ต้องใช้ input method จึงน่าลอง แต่ยังไม่มีใครรายงานผลกับภาษาไทย

```bash
cpak run github.com/bottlesdevs/bottles bottles-cli reg add -b "<bottle>" -k 'HKEY_CURRENT_USER\Software\Wine\X11 Driver' -v UseXIM -d N -t REG_SZ
```

## ไฟล์นอก bottle

Bottles แบบ cpak เข้าถึงได้แค่ `~/.local/share/bottles` และ `~/.local/share/icons`
(ดู `cpak.json` ของ Bottles 67.12) Word จึงไม่ควรเห็น `~/Documents`

ทางที่ง่ายที่สุดคือเก็บไฟล์ใน bottle ถ้าต้องการเปิดสิทธิ์ ให้ปิด Bottles แล้วแก้ค่า
คำสั่งนี้ **แทนที่** รายการเดิมทั้งหมด จึงต้องใส่สองรายการแรกไว้ด้วย

```bash
cpak override github.com/bottlesdevs/bottles -k filesystem -v '[{"path":"home/.local/share/bottles","access":"read-write"},{"path":"home/.local/share/icons","access":"read-write"},{"path":"xdg-documents","access":"read-write"}]'
```

ค่า override ผูกกับรุ่นของ Bottles หลังอัปเดตให้ตรวจใหม่

## เครื่องพิมพ์

`cpak.json` ของ Bottles ตั้ง `socketCups` เป็น `false` ปิด Bottles แล้วลอง:

```bash
cpak override github.com/bottlesdevs/bottles -k socketCups -v true
```

## ไม่เห็น Microsoft ในหน้า Programs

เปิด Pre-Release และใช้ bottle 64 บิตกับ runner `soda-11.0-11` ถึง `39-experimental`
ถ้ายังไม่เห็น รอ cache ของรายการหมดอายุแล้วเปิด Bottles ใหม่
แหล่ง: [programs#500](https://github.com/bottlesdevs/programs/issues/500)

## "The cpak credential broker is missing"

override ที่บันทึกไว้ขาดสิทธิ์ `secrets` ซึ่งใช้เก็บการล็อกอิน อัปเดต cpak และตรวจ override
แหล่งเดียวกัน

## หน้าต่างดำ ค้าง หรือ crash

ลองตามลำดับ และจดผลทุกครั้ง:

1. runner รุ่นใหม่กว่า ถ้ามี
2. ปิด DXVK ใน bottle
3. สลับ Wayland/XWayland ใน bottle
4. runner ของ office-bringup ซึ่งต้อง build เอง

## Office เก่าหรือไม่อัปเดต

ตัวติดตั้งของ Bottles ปิดอัปเดต Office ไว้ (`Updates Enabled="FALSE"`)
จึงไม่ได้แพตช์ความปลอดภัยเองจนกว่าจะเปิดใน File > Account แต่อัปเดตอาจทำให้ Office พังบน Wine ให้สำรอง bottle ก่อน

## แพตช์ Wine

หนึ่งไฟล์ต่อหนึ่งบั๊กใน `patches/` ใส่ทับซอร์สของ office-bringup commit `e47c5428` ตามลำดับชื่อไฟล์

### 0001-windows.ui-run-key-frame-animations

`StartAnimation` ใน `windows.ui` เปลี่ยนเป็นค่าสุดท้ายทันที จึงไม่มีเฟรมระหว่างทาง
แพตช์นี้ทำให้ Opacity, Offset และ Offset.X/Y/Z เปลี่ยนตามเวลา รองรับ easing, delay, วนซ้ำ และการหยุด
และให้ ScopedBatch แจ้ง Completed เมื่อแอนิเมชันจบ

ทดสอบด้วย `tools/composition-animation-check.c` บน Xvfb โดยอ่านสีจากหน้าจอ ตัวเลขมาจากคอนเทนเนอร์ Ubuntu 24.04
และเทสต์เดียวกันผ่านบน GitHub Actions (`debian:sid`) ด้วย:

| | โค้ดเดิม | หลังแพตช์ |
|---|---|---|
| Opacity 1 → 0 | หายทันที | 10 ค่าที่ต่างกันใน 10 ครั้งที่อ่าน |
| Offset 0 → 200 | กระโดดทันที | 8 ตำแหน่งใน 8 ครั้งที่อ่าน |
| Completed | แจ้งทันที | แจ้งหลังแอนิเมชันจบ |

เทสต์ `windows.ui:composition` ของ Wine ได้ผลเท่าเดิมทั้งก่อนและหลัง (171 ข้อ ล้ม 1 ข้อเดียวกันที่บรรทัด 684)
**ยังไม่ได้ทดสอบกับ Office**

ข้อจำกัด:

- มีผลเฉพาะเมื่อ Office วาดผ่าน Windows.UI.Composition ซึ่งตอนนี้ปิดด้วย `_all=0`
- Scale, Size, CenterPoint และ IsVisible ยังกระโดดไปค่าสุดท้าย
- ทุกเฟรมวาดทั้งหน้าต่างและคัดลอกผ่าน CPU จึงอาจกระตุกบนหน้าต่างใหญ่

### 0002-kernelbase-debugger-environment และ 0003-winedbg-keep-debuggee-alive

Office ยก exception `0xe0000002` บนเธรดหลัก ซึ่ง Word รอดได้ถ้า winedbg ทำงานจบ
0002 แก้ environment ที่เพี้ยนก่อนเปิด winedbg ส่วน 0003 ทำให้ winedbg ไม่พาโปรแกรมตายเมื่อสร้างไฟล์ชั่วคราวไม่ได้
รายละเอียดและหลักฐานอยู่ใน [word-crash.md](word-crash.md)

ทดสอบด้วย `tools/debugger-env-check.c` ในคอนเทนเนอร์:

| | ไม่มีแพตช์ | 0002 | 0003 | ทั้งสอง |
|---|---|---|---|---|
| ตัวแปรที่ส่งให้ debugger | เพี้ยน 1 ตัว | ครบ | เพี้ยน 1 ตัว | ครบ |
| `TMP` ใช้ไม่ได้ตั้งแต่แรก | โปรแกรมตาย | โปรแกรมตาย | รอด | รอด |
| ลอง environment 28 ขนาด | ตาย 8 | ตาย 0 | ตาย 0 | ตาย 0 |

### 0004-winex11-redraw-layered-children และ 0005-winex11-layered-child-position

office-bringup วางหน้าต่างลูกแบบ layered (ริบบอนและเนื้อเอกสารของ Office) ไว้ใน X window ของหน้าต่างหลัก
0004 แก้ลูกหายเมื่อหน้าต่างหลักวาดซ้ำ 0005 แก้ลูกอยู่ผิดที่หลังขยายหรือคืนขนาด

ทดสอบด้วย `tools/window-ui-check.c` กับ xfwm4 บน Xvfb: ไม่มีแพตช์ล้ม 7-8 จาก 22 ข้อทุกรอบ,
มี 0004 ล้มบางรอบ (4 จาก 24), มีทั้งสองผ่าน 24 จาก 24 รอบ **ยังไม่ได้ลองกับ Word หรือ KDE Wayland**

### 0006-kernelbase-async-notify-status-block

App-V เขียนผลการแจ้งเตือน registry กลับไปที่ตัวแปรบน stack ซึ่ง `RegNotifyChangeKeyValue()` ของ Wine เลิกใช้แล้ว
คาดว่าเป็นสาเหตุที่ PowerPoint ปิดเองและเธรดของ Word แครช แพตช์ใช้ตัวแปร static สำหรับคำขอแบบ async แทน
ดูข้อ 2 ใน [word-crash.md](word-crash.md)

ทดสอบด้วย `tools/reg-notify-check.c`: ล้มก่อนแพตช์ ผ่านหลังแพตช์ กับ `oow-fix` แครชนี้ไม่เกิดอีกใน PowerPoint และ Excel อย่างละ 1 รอบ

### 0007-msi-c2r-empty-product-code

Excel ถามที่อยู่ของ `ExcelCopilot.js` โดยส่งรหัสผลิตภัณฑ์ว่าง Wine ปฏิเสธ แล้ว Excel สั่งปิดตัวเองด้วย `0x1e2634db`
แพตช์ให้ Wine หารหัสจาก `C2RManifest.*.xml` แทน เป็นการแก้ที่ปลายเหตุ ยังไม่รู้ว่าทำไมรหัสหาย
ดู [excel-powerpoint.md](excel-powerpoint.md)

ทดสอบด้วย `tools/msi-component-check.c`: ล้มก่อนแพตช์ ผ่านหลังแพตช์ กับ Excel จริงเปิดได้ 1 รอบ

### 0008-win32u-represent-idle-client-surfaces

Wine คัดลอกภาพของหน้าต่างลูกขึ้นจอก่อน GPU วาดเฟรมเสร็จ เฟรมสุดท้ายจึงไม่ขึ้นจนกว่าโปรแกรมจะวาดใหม่
แพตช์คัดลอกซ้ำที่ 30, 120 และ 400 ms หลังเฟรมสุดท้าย

- ในเทสต์ เมื่อภาพถึง X server ช้า 20 ms ก่อนแพตช์เฟรมแรกดำ 5 จาก 5 รอบ หลังแพตช์ 0 จาก 5
- ผู้ใช้ลอง `oow-full` กับ Excel แล้วบอกว่าใช้งานได้ (25 ธ.ค. 2026)
- ไม่ได้ทำให้เกิดซ้ำกรณีถูกแอปอื่นบังนาน ๆ บน KDE Wayland

### 0009-windows.ui-shadows-and-geometric-clips

ลองเปิด Windows.UI.Composition ให้ Excel แล้ว Excel ค้างและปิดตัวเองด้วย `0x224d174d` (25 ธ.ค. 2026)
Backtrace อยู่ใน Mso40UIwin32client.dll ตอนเรียก `CreateDropShadow` ซึ่ง Wine ตอบ `E_NOTIMPL`
แพตช์นี้เพิ่มเงา, วงรี, สี่เหลี่ยมมุมมน และการตัดภาพตามรูปทรง ซึ่งเป็นส่วนที่ DLL นี้ขอแล้ว Wine ยังไม่มี

- เทสต์เรียกคำสั่งชุดเดียวกับ Office และอ่านสีจากหน้าจอ ผ่านบน Xvfb **ยังไม่ได้ลองกับ Excel**
- อาจมีคำสั่งอื่นที่ยังขาด เพราะตรวจจากรายการ interface ไม่ได้รัน Office จริง
- เปิดปิดรายแอปด้วย `tools/office-anim.sh` โดยคง `_all=0` ไว้
