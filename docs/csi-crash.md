# Word แครชใน csi.dll

**ยังไม่รู้สาเหตุ และยังไม่แก้** หน้านี้คือวิธีเก็บข้อมูลที่ต้องใช้

## สิ่งที่รู้

- แครชเพราะ null pointer ที่ `csi.dll` (`EntryPoint+0x275ed4`) เรียกจาก `wwlib`
- เกิดตอนเปิดเอกสารจาก OneDrive และอีกครั้งราว 25 วินาทีหลังเปิด Word
- Excel โหลด `csi.dll` ได้โดยไม่แครช
- `csi.dll` เป็นไฟล์ของ Microsoft เราไม่แก้ไฟล์นี้ ต้องหาว่า Wine ตอบ API ตัวไหนผิด

## สิ่งที่ตรวจในซอร์สแล้ว

ช่องว่างที่ [office365_flake](https://github.com/Tombert/office365_flake) เคยเจอใน Wine ตัวอื่น
มีการรองรับแล้วในซอร์สของ runner นี้ จึงไม่ใช่ตัวที่ขาดไปเฉย ๆ:
`CoRegisterActivationFilter`, `SetFileShortNameW`, `FindPackagesByPackageFamily`, `SetThreadpoolTimerEx`,
`QueueUserAPC2`, `ID2D1DeviceContext5::CreateSvgDocument` และ `GetStorageDependencyInformation`

นี่คือผลอ่านซอร์ส ไม่ได้พิสูจน์ว่าแครชหายใน runner ใหม่

## เก็บข้อมูล

ลอง runner ใหม่ก่อน ถ้ายังแครช:

1. จำกัด log ให้เหลือเฉพาะการเรียกจาก `csi.dll` (ไม่งั้น log ใหญ่และ Word ช้ามาก)

```bash
flatpak run --command=bottles-cli com.usebottles.bottles reg add -b office -k 'HKEY_CURRENT_USER\Software\Wine\Debug' -v RelayFromInclude -d csi.dll -t REG_SZ
```

2. เปิด Word ด้วย launcher เดิม โดยตั้ง `WINEDEBUG=+timestamp,+pid,+tid,+seh,+loaddll,+relay`
   และเก็บ stderr ลงไฟล์นอก repo เช่น `~/word-csi.log`
3. ทำให้แครช แล้วสรุป log:

```bash
python3 tools/crash-summary.py ~/word-csi.log > ~/word-csi-summary.txt
```

4. เอาค่าออกเมื่อเสร็จ:

```bash
flatpak run --command=bottles-cli com.usebottles.bottles reg del -b office -k 'HKEY_CURRENT_USER\Software\Wine\Debug' -v RelayFromInclude
```

สรุปจะบอก API ล่าสุดที่คืน 0 หรือ error ก่อนแครช และตัดข้อความ พาธ และ URL ออก
**อย่าส่งหรือ commit log ต้นฉบับ** เพราะอาจมีอีเมล ชื่อไฟล์ และ token อ่านไฟล์สรุปก่อนส่งด้วย

relay เห็นเฉพาะการเรียกฟังก์ชันของ Wine ผ่าน DLL ไม่เห็นการเรียกผ่าน COM หรือ DLL อื่นของ Office
ถ้าไม่มีอะไรน่าสงสัย ขั้นต่อไปคือเพิ่ม `+combase,+ole,+winhttp` และดูรายการ API ที่หายไปด้วย
`tools/import-audit.py` ของ office-bringup กับ `csi.dll` ในเครื่อง
