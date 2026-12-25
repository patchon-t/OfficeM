# ส่งต่องาน: เว็บ → Terminal

วันที่ 25 ธ.ค. 2026

## ทำแล้ว

- `build-wine.yml` สร้าง Wine ของ office-bringup พร้อมแพตช์ของเรา ทดสอบบน Xvfb และแพ็กเป็น artifact
- แพตช์ 0001 ทำให้แอนิเมชันของ Windows.UI.Composition เปลี่ยนตามเวลา ดู [fixes.md](fixes.md)
- `tools/crash-summary.py` สรุป log แครชโดยตัดข้อความส่วนตัว ทดสอบกับ log จำลองเท่านั้น
- วิธีติดตั้ง runner และย้อนกลับ ดู [runner.md](runner.md)

build, `wineboot`, `layered-child-race` และเทสต์แอนิเมชันผ่านทั้งในคอนเทนเนอร์ Ubuntu 24.04 และบน GitHub Actions
ดาวน์โหลด runner ได้จาก [รอบ 51714482073](https://github.com/patchon-t/OfficeM/actions/runs/51714482073) ถึงราว 25 มี.ค. 2027
สองรอบแรก อัปโหลดไม่ได้เพราะชื่อตัวแปร `RUNNER_NAME` ชนกับของ GitHub แก้แล้ว
ขั้นตอนใน runner.md ลองกับ bottle จำลองแล้ว ทั้งติดตั้งและคืนไฟล์สำรอง ยังไม่ได้ลองกับ Bottles จริง

## ยังไม่รู้

- runner ใหม่ใช้กับ Office ได้หรือไม่ และช่วยเรื่องจุดดำ, Overview หรือแครช `csi.dll` หรือไม่
- สาเหตุแครช `csi.dll` ต้องใช้ log จากเครื่องที่มี Office ดู [csi-crash.md](csi-crash.md)
- สถานะไลเซนส์ พิมพ์ไทย บันทึกแล้วเปิดซ้ำ และ PDF

## Terminal เริ่มตรงนี้

1. `docs/status.md` ในเครื่องอาจมีการแก้ที่ยังไม่ commit ให้รวมก่อนดึงของใหม่
2. ติดตั้ง runner ตาม [runner.md](runner.md) โดยคง `EnableWinCompBackEnd\_all=0`
3. เปิด Word อย่างเดียวทิ้งไว้ 5 นาที แล้วลองเอกสารในเครื่อง แล้วค่อยลองเอกสารจาก OneDrive
4. สลับหน้าต่างและ workspace ดูจุดดำ แล้วเปิด Overview
5. ถ้าแครช ทำตาม [csi-crash.md](csi-crash.md)
6. เมื่อ Word นิ่งแล้วเท่านั้น จึงลองเอาค่า `_all=0` ออกเพื่อดูแอนิเมชัน

บันทึกผลลง [status.md](status.md) ทุกข้อ รวมข้อที่ไม่ผ่าน

## รอบบ่าย 25 ธ.ค. 2026

`office-on-wine` รอบ 51714482073 ทำให้ Word ปิดเองและค้าง สาเหตุที่พบและสิ่งที่ยังไม่รู้อยู่ใน [word-crash.md](word-crash.md)
**ข้ามขั้นตอนใน "Terminal เริ่มตรงนี้" ด้านบน** แล้วทำตาม [word-test.md](word-test.md) แทน
