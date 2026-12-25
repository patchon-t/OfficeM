# Word แครชใน csi.dll

**ยังไม่รู้สาเหตุ และยังไม่แก้** หน้านี้คือวิธีเก็บข้อมูลที่ต้องใช้

## สิ่งที่รู้

- แครชเพราะ null pointer ที่ `csi.dll` (`EntryPoint+0x275ed4`) เรียกจาก `wwlib`
- เกิดตอนเปิดเอกสารจาก OneDrive และอีกครั้งราว 25 วินาทีหลังเปิด Word
- Excel โหลด `csi.dll` ได้โดยไม่แครช
- รอบ 25 ธ.ค. กับ runner ใหม่ Word ปิดเองโดยไม่ได้โหลด `csi.dll` เป็นคนละปัญหา ดู [word-crash.md](word-crash.md)
- `csi.dll` เป็นไฟล์ของ Microsoft เราไม่แก้ไฟล์นี้ ต้องหาว่า Wine ตอบ API ตัวไหนผิด

## สิ่งที่ตรวจในซอร์สแล้ว

ช่องว่างที่ [office365_flake](https://github.com/Tombert/office365_flake) เคยเจอใน Wine ตัวอื่น
มีการรองรับแล้วในซอร์สของ runner นี้ จึงไม่ใช่ตัวที่ขาดไปเฉย ๆ:
`CoRegisterActivationFilter`, `SetFileShortNameW`, `FindPackagesByPackageFamily`, `SetThreadpoolTimerEx`,
`QueueUserAPC2`, `ID2D1DeviceContext5::CreateSvgDocument` และ `GetStorageDependencyInformation`

นี่คือผลอ่านซอร์ส ไม่ได้พิสูจน์ว่าแครชหายใน runner ใหม่

## เก็บข้อมูล

ใช้ [`tools/office-log.sh`](../tools/office-log.sh) ซึ่งรัน Word ใน sandbox เดียวกับ launcher (`tools/openWithOffice`)
ด้วย environment ของ Bottles และเปลี่ยนเฉพาะ `WINEDEBUG`

การตั้ง `WINEDEBUG` ก่อนเรียก launcher **ไม่ได้ผล** Bottles 67.12 ตัดตัวแปรที่ไม่อยู่ในรายการของ bottle ทิ้ง
(`Limit_System_Environment: true`) แล้วใส่ `fixme-all` เอง

1. ลองแบบทั่วไปก่อน ใช้หาว่าแครชอยู่ใน DLL ไหน:

```bash
tools/office-log.sh word
```

2. ถ้าแครชใน `csi.dll` จึงเก็บการเรียก API จำกัดให้เหลือเฉพาะ `csi.dll` (ไม่งั้น log ใหญ่และ Word ช้ามาก):

```bash
flatpak run --command=bottles-cli com.usebottles.bottles reg add -b office -k 'HKEY_CURRENT_USER\Software\Wine\Debug' -v RelayFromInclude -d csi.dll -t REG_SZ
```

```bash
tools/office-log.sh word --csi
```

3. เอาค่าออกเมื่อเสร็จ:

```bash
flatpak run --command=bottles-cli com.usebottles.bottles reg del -b office -k 'HKEY_CURRENT_USER\Software\Wine\Debug' -v RelayFromInclude
```

ปิด Word และ Bottles ก่อนรันคำสั่ง `reg` ทุกครั้ง

log และไฟล์สรุปอยู่ใน `~/office-logs` สรุปบอก exception ตามเวลา ผลของ winedbg ช่วงที่เงียบ และ API ล่าสุดที่คืน 0 หรือ error
โดยตัดข้อความ พาธ และ URL ออก **อย่าส่งหรือ commit log ต้นฉบับ** เพราะอาจมีอีเมล ชื่อไฟล์ และ token อ่านไฟล์สรุปก่อนส่งด้วย

ถ้า Word ค้าง ให้รัน `tools/office-log.sh word --hang` จาก Terminal อีกอันก่อนกดปิดหน้าต่าง

relay เห็นเฉพาะการเรียกฟังก์ชันของ Wine ผ่าน DLL ไม่เห็นการเรียกผ่าน COM หรือ DLL อื่นของ Office
ถ้าไม่มีอะไรน่าสงสัย ขั้นต่อไปคือเพิ่ม `+combase,+ole,+winhttp` และดูรายการ API ที่หายไปด้วย
`tools/import-audit.py` ของ office-bringup กับ `csi.dll` ในเครื่อง
