# Excel และ PowerPoint (25 ธ.ค. 2026)

## ผลจากเครื่องผู้ใช้ (12:35 น. เปิดด้วย launcher แอปละหนึ่งครั้ง)

**ทั้งสองแอปปิดเอง** ยังไม่ได้ยืนยันชื่อ runner

| แอป | เกิดอะไร | ที่ยังไม่รู้ |
|---|---|---|
| Excel | วาดหน้าต่างขนาด 1920x1023 ได้ แล้ว Excel สั่งปิดตัวเองด้วยรหัส `0x1e2634db` บนเธรดหลัก เพราะฟังก์ชันของ Mso30win32client (ordinal 14883) คืนค่าว่าไม่สำเร็จ | ขออะไรแล้วไม่ได้ คาดว่าเป็นข้อความ UI จากไฟล์ resource |
| PowerPoint | เธรดรองไปรันที่ที่อยู่ 0 แล้วมี `Usage: winedbg` และปิดก่อนสร้างพื้นที่วาดหน้าต่าง | คาดว่าเป็นแครช App-V ตัวเดียวกับ Word แต่ log นี้ไม่มี backtrace |

แพตช์ 0002 และ 0003 **ไม่พอสำหรับสองกรณีนี้** ทั้งคู่เป็นแครชที่ทำงานต่อไม่ได้ ช่วยได้แค่ให้ winedbg พิมพ์ backtrace
ทดสอบแล้วว่าโปรแกรมที่รันที่ที่อยู่ 0 ยังถูกปิดแม้มีแพตช์

## ฟังก์ชันที่ Wine ไม่มี (ตรวจจากไฟล์)

นี่คือผลเทียบรายชื่อฟังก์ชันที่ Office 16.0.20326.20498 เรียกจาก DLL ของ Windows
(ไฟล์หลักและ DLL ที่โหลดต่อ แอปละ 32-38 ไฟล์) กับสิ่งที่ `office-on-wine` และ `soda-11.0-39-experimental` มี
แพตช์ 0002-0005 ไม่ได้เปลี่ยนรายการนี้ จึงใช้กับ `oow-fix` ได้ด้วย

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
