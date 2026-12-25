# Excel และ PowerPoint (25 ธ.ค. 2026)

## ผลจากเครื่องผู้ใช้ (12:35 น. เปิดด้วย launcher แอปละหนึ่งครั้ง)

**ทั้งสองแอปปิดเอง** PowerPoint ลองซ้ำเวลา 12:42 น. ก็ปิดเอง ที่อยู่ใน log รอบนั้นตรงกับ DLL ของ runner `office-on-wine`

| แอป | เกิดอะไร | ที่ยังไม่รู้ |
|---|---|---|
| Excel | วาดหน้าต่างขนาด 1920x1023 ได้ แล้ว Excel สั่งปิดตัวเองด้วยรหัส `0x1e2634db` บนเธรดหลัก เพราะฟังก์ชันของ Mso30win32client (ordinal 14883) คืนค่าว่าไม่สำเร็จ | ขออะไรแล้วไม่ได้ คาดว่าเป็นข้อความ UI จากไฟล์ resource |
| PowerPoint | สองเธรดเครือข่ายไปรันที่ที่อยู่ 0 ห่างกัน 4 มิลลิวินาที แล้วมี `Usage: winedbg` | ต้องยืนยันกับ Office จริงว่าแพตช์ 0006 พอ |

PowerPoint แครชแบบเดียวกับสองเธรดแรกของ Word คาดว่าเกิดจากบั๊กที่แพตช์ 0006 แก้ ดูข้อ 2 ใน [word-crash.md](word-crash.md)
แพตช์ 0002 และ 0003 ช่วยแครชแบบนี้ไม่ได้

Excel ลองซ้ำเวลา 12:49 น. ปิดเองด้วย**แครชแบบเดียวกับ PowerPoint** ใน hook ของ App-V ราว 0.4 วินาทีหลังถามเรื่อง Safe Mode
Excel จึงมีสองปัญหา: แครชนี้ ซึ่งคาดว่าแพตช์ 0006 แก้ได้ และ `0x1e2634db` ในตารางข้างบน ซึ่งไม่เกิดในรอบนี้

### หลังเปลี่ยนเป็น `oow-fix` (13:11 น.)

PowerPoint เปิดได้และปิดตามปกติหลังราว 70 วินาที ไม่มี access violation ใน log และไม่ถามเรื่อง Safe Mode
ก่อนหน้านี้กับ `office-on-wine` ปิดเองทั้งสองครั้งที่ลอง ผลนี้ตรงกับที่คาดว่าแพตช์ 0006 แก้แครช แต่ยังมีแค่รอบเดียว

Excel (13:13 น.) ไม่มีแครชในเธรดเครือข่ายแล้ว แต่**ยังปิดเอง**ราว 9 วินาทีหลังถามเรื่อง Safe Mode ด้วย `0x1e2634db` บนเธรดหลัก

### `0x1e2634db` คืออะไร

Excel ถามที่อยู่ของ `ExcelCopilot.js` (หมายเลขไฟล์ `0xd9`) จาก Mso98win32client แล้วไม่ได้ จึงสั่งปิดตัวเอง
ไฟล์มีอยู่จริงที่ `root\Office16\sdxs\FA000000140` Office หาไฟล์นี้ด้วย `MsiGetComponentPathW`
กับ component `{E022FA40-D6FB-4FCF-8CBD-C10C290456A8}` ซึ่ง Wine อ่านจาก `C2RManifest.*.xml`
log `--msi` (13:18 น.) แสดงว่า Excel ส่ง**รหัสผลิตภัณฑ์เป็นสตริงว่าง** Wine จึงตอบ `INSTALLSTATE_INVALIDARG`
ช่วงต้นของรอบเดียวกัน Office ยังส่งรหัส `{9AC08E99-230B-47e8-9721-4577B7F124EA}` ได้ถูก รหัสว่างเริ่มราว 6 วินาทีต่อมา
และการถามทุกครั้งหลังจากนั้นว่างหมด **ยังไม่รู้ว่าอะไรทำให้รหัสหาย** คาดว่ามาจากขั้นตรวจไลเซนส์ของ Office

แพตช์ 0007 ให้ Wine หารหัสจาก manifest เมื่อรหัสว่าง เทสต์ล้มก่อนแพตช์และผ่านหลังแพตช์
กับ Excel จริง (13:48 น.) เปิดผ่านจุดเดิมได้ เปิดอยู่เกิน 2 นาทีโดยไม่มีแครช ลองแล้ว 1 รอบ

## ฟังก์ชันที่ Wine ไม่มี (ตรวจจากไฟล์)

นี่คือผลเทียบรายชื่อฟังก์ชันที่ Office 16.0.20326.20498 เรียกจาก DLL ของ Windows
(ไฟล์หลักและ DLL ที่โหลดต่อ แอปละ 32-38 ไฟล์) กับสิ่งที่ `office-on-wine` และ `soda-11.0-39-experimental` มี
แพตช์ 0002-0007 ไม่ได้เปลี่ยนรายการนี้ จึงใช้กับ `oow-fix` ได้ด้วย

ขาดหรือเป็น stub ไม่ได้แปลว่าแครชแน่ แต่ถ้าโปรแกรมเรียกจริงจะแครช

| แอป | ฟังก์ชันที่ไม่มี | ใช้ทำอะไร |
|---|---|---|
| ทุกแอป (App-V) | `RtlEnumerateGenericTableAvl`, `RtlIsGenericTableEmptyAvl`, `RtlDeleteElementGenericTableAvl`, `RtlIsNameInExpression` | ตารางภายในและเทียบชื่อไฟล์ของ App-V |
| ทุกแอป | `CreateStreamOverRandomAccessStream`, `TTGetEmbeddedFontInfo`, `DeriveAppContainerSidFromAppContainerName` | stream ของ WinRT, ฟอนต์ที่ฝังในไฟล์, Office Add-in |
| Excel | `GetPointerFrameInfo`, `GetPointerFrameInfoHistory` และ 4 ตัวใน `ninput.dll` | จอสัมผัสและปากกา **อย่าใช้จอสัมผัสกับ Excel** |
| PowerPoint | `MFCreateTranscodeProfile`, `MFCreateTranscodeTopology`, `MFCreateDeviceSource` และอีก 2 ตัวใน `mf.dll` | ส่งออกวิดีโอ, กล้องและไมโครโฟน |
| PowerPoint | `PropVariantGetElementCount` | อ่านคุณสมบัติไฟล์ |
| PowerPoint กับ Soda เท่านั้น | `UiaDisconnectAllProviders` | accessibility `office-on-wine` มีเป็นฟังก์ชันเปล่า ซึ่งไม่แครช |

## สรุป

- ไม่พบอะไรที่อธิบายจอดำของ PowerPoint หรือตารางขาวและคลิกผิดเซลล์ของ Excel ได้ ต้องดูตอนเปิดจริง
- PowerPoint ควรลองกับ runner ใน repo นี้ก่อน Soda เพราะ Soda ขาดไปหนึ่งตัว
- ถ้า log มี `unimplemented function` ตรงกับชื่อในตาราง ให้เขียนแพตช์สำหรับตัวนั้น ยังไม่เขียนล่วงหน้าเพราะไม่มีหลักฐานว่าถูกเรียก
