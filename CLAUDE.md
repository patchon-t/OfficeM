# office-on-wine

## เป้าหมาย

ทำให้ Microsoft 365 ตัวจริงใช้งานได้บน Linux ผ่าน Wine/Bottles โดยไม่ใช้ Windows VM
และเปิดซอร์สทั้งหมด เพื่อให้คนอื่นทำตามได้ตั้งแต่ต้นจนจบ

ลำดับ: Word ก่อน แล้วค่อย Excel และ PowerPoint

**เวอร์ชัน 0.1 ถือว่าเสร็จเมื่อ Word ทำได้ครบ:** ติดตั้ง, ล็อกอิน, พิมพ์ภาษาไทย,
แสดงฟอนต์ TH Sarabun PSK ถูกต้อง, บันทึกและเปิดไฟล์ .docx ซ้ำได้, พิมพ์หรือส่งออก PDF ได้

ตอบผู้ใช้เป็นภาษาไทย ส่วน README มีทั้งภาษาไทยและอังกฤษ

## สิ่งที่รู้แล้ว (ตรวจซ้ำ 24 ธ.ค. 2026)

ผลจากเครื่องผู้ใช้อยู่ใน `docs/status.md` และ `docs/fixes.md` ส่วนด้านล่างนี้มาจากการอ่านเว็บ
เครื่องผู้ใช้ใช้ Bottles **Flatpak** กับแผน **Personal** ซึ่งติดตั้งสำเร็จแล้ว ไม่ได้ใช้ cpak
ให้เปิดแหล่งอ้างอิงตรวจซ้ำก่อนใช้ เพราะโปรเจกต์เหล่านี้เปลี่ยนเร็ว

### Bottles + Soda runner (ทางหลัก)
แหล่ง: https://github.com/bottlesdevs/programs/issues/500

- issue ให้ใช้ **cpak 2.14.13 ขึ้นไป** (ล่าสุด 2.14.22) กับ Bottles ตัวล่าสุดจากสาขา main (67.12):
  `cpak install -b main github.com/bottlesdevs/bottles`
- บน Ubuntu ที่จำกัด user namespace ต้องรัน `cpak system setup` ซึ่งใช้สิทธิ์ผู้ดูแล
- ขั้นตอน: เปิด Pre-Release ใน Preferences > Advanced > ติดตั้ง runner `soda-11.0-X-experimental`
  ตัวใหม่สุด > สร้าง bottle แบบ Software ด้วย runner นั้น > Programs > Microsoft >
  Microsoft 365 Business หรือ Enterprise (ไม่มีตัวติดตั้งสำหรับ Personal/Family)
- runner ใหม่สุดคือ `soda-11.0-39-experimental` (26 พ.ย. 2026)
- ข้อมูล Bottles แบบ cpak อยู่ที่ `~/.local/share/bottles` บนเครื่องจริง
- ค่าเริ่มต้นของ cpak ไม่ให้ Bottles เข้าถึง `~/Documents` และเครื่องพิมพ์ (CUPS) ดู `docs/fixes.md`
- ตัวติดตั้งปิดอัปเดต Office ไว้
- ตัวติดตั้งโหลด Office จาก Microsoft เอง ไม่มีไฟล์ Office แนบมา
- ผู้พัฒนาเตือนว่ายังไม่เสถียรและไม่ควรใช้งานประจำวัน

ปัญหาที่มีรายงาน (จากเนื้อหาหลักของ issue บางข้ออาจแก้ไปแล้ว; อ่านความเห็นได้ไม่ครบ):

| แอป | อาการ |
|---|---|
| Word | หน้าต่างดำ, crash ก่อนเปิด, ตัวเลือกบางอันไม่มีขอบ, ฟอนต์บางตัวในรายการแสดงผิด, กด Activate แล้วอาจ crash |
| Excel | คลิกแล้วเลือกผิดเซลล์, พื้นที่ตารางขาว, CONCAT ขึ้น #NAME? |
| PowerPoint | ริบบอนกับสไลด์แยกหน้าต่างบน Wayland, ปรับขนาดบน XWayland แล้วดำหรือปิด, crash ตอนเพิ่มสไลด์ |
| Outlook | ปิดเองหลังเปิด, ซิงก์ค้าง |
| OneNote | วาดหน้าจอทับกัน |

ถ้าหน้าตาเหมือน Office รุ่นเก่า ให้เปิดอัปเดตจากหน้า Account แล้วเปิดใหม่

### office-bringup (งานของนักพัฒนาอิสระ ไม่ใช่ทีม Bottles)
แหล่ง: https://github.com/mouthmantra/office-bringup (สถานะ 6 ธ.ค. 2026)

- ใช้ Proton Wine รวมกับแพตช์ของ Soda และแพตช์ของตัวเอง
- Word: ล็อกอิน ไลเซนส์ และแก้ไขเอกสารได้ (Microsoft 365 Home บน Fedora/GNOME ด้วย Wine ที่ build เอง)
- PowerPoint: ใน Bottles ขึ้นหน้าจอดำหลังล็อกอิน ยังไม่แก้
- Excel, Outlook, OneNote: ยังไม่ทดสอบ
- ควรอ่าน `docs/findings.md` ก่อนไล่บั๊กเอง (`handoff-2026-12-05.md` เป็นบันทึกเก่า ปัญหา Word ค้างในนั้นแก้แล้ว)
- สัญญาอนุญาต LGPL-2.1 or later

### อื่น ๆ
- https://github.com/Tombert/office365_flake ใช้ umu-launcher กับ GE-Proton หรือ ProtoSoda
  ล็อกอินบัญชีส่วนตัวได้ แต่ยังไม่เคยยืนยันไลเซนส์ของ Microsoft 365; มีตารางวิธีแก้บั๊กละเอียด (LGPL-2.1 or later)
- CrossOver: **ยังยืนยันไม่ได้สำหรับ Linux** (เว็บ CodeWeavers ไม่ให้เปิดอัตโนมัติ) ผลค้นหาแสดงคะแนนฝั่ง Mac ที่ 26.3.0:
  Office 365 "Will Not Install" ส่วน "Installs, Will Not Run" เป็นของ Outlook 365 ให้เปิดดูเองที่
  https://www.codeweavers.com/compatibility/crossover/microsoft-office-365

### ยังไม่รู้ ต้องหาคำตอบ
- การพิมพ์ไทย (สระ วรรณยุกต์ การตัดคำ การสลับภาษา) ไม่พบรายงานเลย
- TH Sarabun PSK แสดงและจัดหน้าตรงกับ Windows หรือไม่
- การพิมพ์ออกเครื่องพิมพ์ และพฤติกรรมบน KDE Wayland
- สถานะไลเซนส์ (Personal) หลังล็อกอิน
- สาเหตุที่ Word แครชใน `csi.dll` (`docs/csi-crash.md`)
- แพตช์ 0006 แก้แครช App-V ของ Word และ PowerPoint จริงหรือไม่ และ Word ค้างรออะไร (`docs/word-crash.md`)
- แพตช์ 0007 ทำให้ Excel เปิดได้หรือไม่ และทำไมรหัสผลิตภัณฑ์ของ Office กลายเป็นค่าว่าง (`docs/excel-powerpoint.md`)

## แบ่งงาน

### Claude Code บนเว็บ: เตรียม
ไม่มีจอของผู้ใช้และล็อกอิน Microsoft ไม่ได้ จึงห้ามสรุปว่า Office ใช้งานได้

1. ตรวจแหล่งอ้างอิงด้านบน แล้วแก้ข้อมูลที่เก่าในไฟล์นี้
2. เขียน `install.sh` ที่ตรวจเครื่องก่อน บอกว่าจะทำอะไร และรันซ้ำได้ มีโหมด `--check` ที่ไม่แก้อะไร
3. เขียน `README.md`, `docs/status.md` (ทุกช่องเริ่มที่ "ยังไม่ทดสอบ"), `docs/fixes.md`
4. เขียน `docs/test-plan.md` เป็นรายการทดสอบ Word ทีละข้อ
5. ตรวจสคริปต์ด้วย `bash -n` และ `shellcheck`
6. เขียน `docs/handoff.md` ว่าทำอะไรแล้ว อะไรไม่แน่ใจ และ Terminal ต้องเริ่มตรงไหน

build Wine ผ่าน `.github/workflows/build-wine.yml` ถามผู้ใช้ก่อน push

### Claude Code บน Terminal: ลงมือและทดสอบ
1. อ่าน `docs/handoff.md` แล้วรัน `./install.sh --check`
2. ติดตั้งด้วย runner ที่มีอยู่แล้ว ผู้ใช้ล็อกอิน Microsoft เอง
3. ทดสอบตาม `docs/test-plan.md` แล้วบันทึกผลจริงใน `docs/status.md`
   พร้อมเวอร์ชัน Bottles, runner, Office และ Ubuntu
4. แก้ทีละบั๊ก ลองตั้งค่าหรือเปลี่ยน runner ก่อน แล้วค่อยแพตช์ Wine
5. แพตช์หนึ่งไฟล์ต่อหนึ่งบั๊กใน `patches/` และอธิบายใน `docs/fixes.md`

## กติกา

- เขียนว่า "ใช้ได้" เฉพาะสิ่งที่ทดสอบจริงแล้ว
- repo นี้เป็น Public ห้าม commit ไฟล์ Office, คีย์, ไฟล์ฟอนต์, Wine prefix
  หรือ log ที่มีอีเมล ชื่อผู้ใช้ หรือ token
- ใช้ไลเซนส์ Microsoft ของผู้ใช้เท่านั้น ห้ามใส่วิธีแคร็กหรือเลี่ยงการ activate
- สัญญาอนุญาตของ repo คือ LGPL-2.1 ตรวจสัญญาอนุญาตก่อนคัดลอกโค้ดคนอื่น และใส่เครดิต
- README ต้องบอกว่าเป็นโปรเจกต์ทดลอง และไม่เกี่ยวข้องกับ Microsoft
- ถามผู้ใช้ก่อนใช้ sudo
- ห้ามแก้ไฟล์ของ Microsoft และห้ามตั้ง `DisableHardwareAcceleration=1` (หน้าต่างขาว)
- ห้ามแตะพาร์ทิชัน Windows, ไดรฟ์ DATA (NTFS) และ VM ที่มีอยู่ ให้วาง bottle บนไดรฟ์ Linux
