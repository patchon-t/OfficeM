# ติดตั้ง runner และย้อนกลับ

runner นี้คือ Wine จาก [office-bringup](https://github.com/mouthmantra/office-bringup) (LGPL-2.1)
ที่ commit `e47c5428` บวกแพตช์ใน [`patches/`](../patches) สร้างด้วย
[build-wine.yml](../.github/workflows/build-wine.yml) แต่ละรอบสร้างสามตัว:

| artifact และชื่อ runner | แพตช์ของเรา | ใช้เมื่อ |
|---|---|---|
| `oow-fix` | 0002-0008 | **ลองตัวนี้ก่อน** แก้แครช App-V, Excel หาไฟล์ไม่เจอ, Word ปิดเองและหน้าต่างลูกหาย |
| `oow-bringup` | ไม่มี | เทียบว่าปัญหามาจากแพตช์ของเราหรือไม่ |
| `oow-full` | 0001-0008 | เหมือน `oow-fix` และมีแพตช์แอนิเมชันด้วย แอนิเมชันมีผลเฉพาะแอปที่เปิด Windows.UI.Composition |

**รอบที่มีแพตช์ 0008 และ `oow-full` ยังไม่เคยทดสอบกับ Office จริง** ผลของรอบก่อนอยู่ใน [status.md](status.md)

office-bringup รายงานว่า Word ใช้ได้กับ Wine ของเขา PowerPoint เคยจอดำ และ Excel ยังไม่ได้ทดสอบ

ตัวอย่างใช้ bottle ชื่อ `office` ใน Bottles แบบ Flatpak

## 1. เตรียม

ดาวน์โหลด artifact `oow-fix` จากรอบล่าสุดของ build-wine ในหน้า [Actions](https://github.com/patchon-t/OfficeM/actions/workflows/build-wine.yml)
ที่ผ่านทุกขั้น (ต้องล็อกอิน GitHub, artifact หมดอายุใน 90 วัน) แล้วแตกไฟล์ zip ใช้ที่ว่างรวมราว 2.5 GB
ให้วางบนไดรฟ์ Linux จากนั้นตรวจและแตก `tar.zst` (ตัวอื่นเปลี่ยน `oow-fix` เป็นชื่อนั้นทุกคำสั่ง):

```bash
sha256sum -c oow-fix.tar.zst.sha256
```

```bash
tar --zstd -xf oow-fix.tar.zst
```

```bash
cd oow-fix
```

สคริปต์ต้องใช้โมดูล yaml ของ Python คำสั่งนี้ต้องไม่ขึ้น error:

```bash
python3 -I -c 'import yaml'
```

## 2. ตัดการปิดแอนิเมชันออกจากสคริปต์

`tools/bottles-setup.sh` ตั้ง `DisableAnimations=1` และแก้ `UserPreferencesMask`
ทั้งใน registry และในกฎของ Bottles ที่ใส่ซ้ำทุกครั้งที่เปลี่ยน component
ถ้าแก้แค่ registry ทีหลัง ค่าจึงกลับมาอีก ให้ทำสำเนาที่ไม่มีสองค่านี้:

```bash
sed -e '/DisableAnimations/d' -e '/UserPreferencesMask/d' tools/bottles-setup.sh > tools/bottles-setup-anim.sh
```

## 3. ติดตั้ง

ปิด Office และ Bottles ให้หมดก่อน แล้วดูว่าจะเปลี่ยนอะไร คำสั่งนี้ไม่แก้ไฟล์:

```bash
RUNNER=oow-fix BOTTLE=office bash tools/bottles-setup-anim.sh --check
```

```bash
RUNNER=oow-fix BOTTLE=office bash tools/bottles-setup-anim.sh --apply
```

สคริปต์สำรอง `bottle.yml` และ registry ไว้ใน `backups/bottle-office-<เวลา>/` **อย่าลบโฟลเดอร์นี้**
แล้วเปลี่ยน runner, ตั้ง `EnableWinCompBackEnd\_all=0` กับ `UseXIM=N` และคัดลอก ICU 68 ลง bottle

ถ้าติดตั้งรุ่นใหม่ทับ ให้ใช้ชื่อ `RUNNER` ใหม่ เพราะสคริปต์ไม่เขียนทับโฟลเดอร์ runner ที่มีอยู่

## ย้อนกลับ

1. ปิด Office และ Bottles
2. คืนไฟล์ที่สำรองไว้ แทน `<เวลา>` ด้วยชื่อโฟลเดอร์จริง:

```bash
cp -a backups/bottle-office-<เวลา>/. ~/.var/app/com.usebottles.bottles/data/bottles/bottles/office/
```

3. เปิด Bottles แล้วตรวจว่า runner กลับเป็น `soda-11.0-39-experimental`

ชุดสำรองเก็บสถานะก่อนติดตั้งแต่ละครั้ง ถ้าจะกลับไป Soda ให้ใช้ชุด **แรก** ที่ทำก่อนลอง `office-on-wine`
ชุดที่ทำตอนเปลี่ยนจาก `office-on-wine` เป็น `oow-fix` จะพากลับไปที่ `office-on-wine`

runner ใหม่และไฟล์ ICU ยังอยู่ในเครื่อง แต่ไม่ถูกเลือกใช้เป็น runner แล้ว
การคืน registry ทำให้ค่าที่ Office เปลี่ยนหลังติดตั้ง runner หายไป และอาจต้องล็อกอินใหม่
ไฟล์ระบบของ Wine ใน `drive_c/windows` ไม่ได้อยู่ในชุดสำรองนี้ Wine จะปรับให้ตรงกับ runner เมื่อเปิด bottle
ถ้ามีที่ว่างพอ ให้สำรองทั้ง bottle ก่อนเริ่ม

## ลอง Windows.UI.Composition (ทีหลัง)

แพตช์แอนิเมชันมีผลเฉพาะเมื่อ Office วาดผ่าน Windows.UI.Composition ซึ่งตอนนี้ปิดด้วย `_all=0`
เปิดหลังจาก Word นิ่งแล้วเท่านั้น เพราะเคยทำให้ Word ค้าง และต้องแก้ทั้ง registry กับกฎ "Office on Wine" ใน Bottles
ถ้าค้าง ให้ตั้งกลับเป็น 0

## สร้างเอง

ดูขั้นตอนใน `build-wine.yml` หลัง build เสร็จ ทดสอบด้วย `tools/test-runner.sh <โฟลเดอร์ office-bringup> "<เลขแพตช์ที่ใส่>"`
