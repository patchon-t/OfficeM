# ปัญหาและวิธีแก้

**ยังไม่มีข้อไหนทดสอบในโปรเจกต์นี้** ทุกข้อเป็นแนวทางจากแหล่งอื่นหรือจากการอ่านซอร์ส
เมื่อทดสอบแล้วให้ระบุรุ่น ผล และรหัสข้อใน [test-plan.md](test-plan.md)

ลองทีละอย่าง สำรอง bottle ก่อน และแพตช์ Wine เป็นทางเลือกสุดท้าย

ในหน้านี้ `<bottle>` คือชื่อ bottle ของคุณ คำสั่งตั้ง registry ใช้ `bottles-cli` ผ่าน cpak

## ไม่เห็นเคอร์เซอร์ เมนูเพี้ยน หรือพิมพ์หน่วง หลังเปิดใช้ไลเซนส์

แหล่ง: [office-bringup findings](https://github.com/mouthmantra/office-bringup/blob/main/docs/findings.md)
Office ที่มีไลเซนส์แล้วเปลี่ยนไปวาดผ่าน Windows.UI.Composition ซึ่ง Soda ทำไว้ไม่ครบ
ค่านี้ทำให้กลับไปใช้ Direct3D ผู้เขียนทดสอบกับ Wine ที่ build เอง ไม่ใช่ Soda ล้วน

```bash
cpak run github.com/bottlesdevs/bottles bottles-cli reg add -b "<bottle>" -k 'HKEY_CURRENT_USER\Software\Microsoft\Office\16.0\Common\Graphics\EnableWinCompBackEnd' -v _all -d 0 -t REG_DWORD
```

## พิมพ์หน่วงหรือแป้นไทยผิด (X11/XWayland)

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

ยังไม่มี เมื่อมีให้ใช้หนึ่งไฟล์ต่อหนึ่งบั๊กใน `patches/` และเพิ่มหัวข้อที่นี่ว่าแก้อะไร ทดสอบอย่างไร และที่มา
