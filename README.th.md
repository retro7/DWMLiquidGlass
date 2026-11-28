# DWMLiquidGlass

วัสดุ Liquid Glass บนแถบชื่อและกรอบหน้าต่างของ Windows

DWMLiquidGlass เป็น**เวอร์ชันดัดแปลงของ [DWMBlurGlass](https://github.com/Maplespe/DWMBlurGlass) ของ Maplespe** (LGPL-3.0)
ใช้วิธีเข้าไปใน Desktop Window Manager แบบเดียวกับ DWMBlurGlass แล้วเพิ่มวัสดุ LiquidGlass ที่ค่ามาจาก
[liquid-glass-windows](https://github.com/retro7/liquid-glass-windows) ซึ่งวัดเทียบกับคลิปอัดหน้าจอ iOS 27 (ตั้ง slider กระจกใกล้ More Clear)

[English](README.md)

> **สถานะ: ทดลอง ขั้นที่ 1** build ผ่านและวัสดุแสดงผลถูกต้องในโปรแกรม preview แต่**ยังไม่เคยรันจริงใน DWM**
> ควรลองใน virtual machine หรือเครื่องสำรองก่อน
>
> **รุ่น Windows** โค้ดมาจาก DWMBlurGlass 2.3.1 ซึ่งรองรับ Windows 10 2004 ถึง Windows 11 24H2 บน build **26300**
> (ตรวจ 28 พ.ย. 2026) ฟังก์ชันของ DWM ที่ต้องแก้ 19 จาก 124 ตัวไม่มีชื่อเดิมแล้ว: `CCustomBlur` ถูกแทนด้วย `CBlurRenderingGraph`,
> `CText` หายไป และ `CTopLevelWindow::GetBorderMargins` กับอีกหลายตัวถูกลบหรือย้าย การติดตั้งจึงจะปฏิเสธบน build แบบนี้
> (หน้าตั้งค่าเตือน และ `--install` หยุด) เพราะถ้าโหลดเข้าไป DWM น่าจะพัง ส่วน `tools\symcheck` ใช้ค้นว่าฟังก์ชันย้ายไปไหน

## ทำอะไร และไม่ทำอะไร

| | |
|---|---|
| เปลี่ยน | แถบชื่อและกรอบที่ Windows วาดเอง: File Explorer, Notepad, Control Panel, Paint, Task Manager และแอป Win32 แบบดั้งเดิม |
| ไม่เปลี่ยน | แอปที่วาดแถบชื่อเอง (เบราว์เซอร์, VS Code, แอป Store/WinUI ส่วนใหญ่) และเนื้อหาในหน้าต่าง ซึ่งแอปวาดทึบ |
| วัสดุ | เบลอสิ่งที่อยู่หลังหน้าต่างเล็กน้อย, เพิ่มความอิ่มสี, ผสมสีกระจกทับ (กระจกมืด: เทา 0.124 ทับ 72%) และเส้นแสงบางที่ขอบบน |
| ยังไม่มี | **การหักเห** ระบบ Windows.UI.Composition ที่ขั้นนี้ใช้รัน shader ของเราเองไม่ได้ แถบภาพสะท้อนที่ขอบซึ่งเป็นเอกลักษณ์ของ Liquid Glass จึงยังไม่มี ขั้นที่ 2 จะเพิ่มในโค้ดเบลอของ DWM เอง |

## ความปลอดภัย

DWMLiquidGlass รันโค้ด**ข้างใน `dwm.exe`** ซึ่งเป็น process ที่วาดทั้งหน้าจอ ด้วยสิทธิ์ administrator

- ถ้าพัง DWM จะเริ่มใหม่เอง (จอดับวูบ) ถ้า DWM เริ่มใหม่อีกภายใน 10 วินาที โปรแกรมจะหยุดโหลดแล้วถามว่าจะลองใหม่ไหม (ระบบเดิมของ DWMBlurGlass)
- จะไม่ยอมโหลดถ้า **DWMBlurGlass** โหลดอยู่ เพราะทั้งสองแก้ฟังก์ชันชุดเดียวกัน ให้ถอน DWMBlurGlass แล้ว sign out/sign in ก่อน
- อาศัยไฟล์ symbol ของ Microsoft สำหรับ Windows รุ่นที่ใช้อยู่ หลังอัปเดต Windows ให้ดาวน์โหลด symbol ใหม่ ฟังก์ชันที่หาไม่เจอจะถูกข้าม ไม่เดา
- ควรเก็บไว้ในโฟลเดอร์ที่แก้ได้เฉพาะ administrator (เช่น `C:\Program Files\DWMLiquidGlass`) เพราะงานตอน sign-in รันมันด้วยสิทธิ์ administrator และโปรแกรมจะไม่ยอมรันจากในโฟลเดอร์ผู้ใช้
- โปรแกรม antivirus บางตัวอาจเตือนเรื่องการฉีด DLL

**ถ้ามีปัญหา:** เปิดหน้าตั้งค่าแล้วกด Uninstall ถ้าใช้หน้าจอไม่ได้ ให้เข้า Safe Mode แล้วเปลี่ยนชื่อหรือลบ `DWMLiquidGlassExt.dll` ในโฟลเดอร์ DWMLiquidGlass แล้ว restart จากนั้นลบงานตอน sign-in ด้วยคำสั่งนี้ใน command prompt แบบ administrator:

```
schtasks /delete /tn DWMLiquidGlass_Extend /f
```

## ลองดูวัสดุโดยไม่แตะ DWM

`tools\preview\preview.exe` วาด brush ตัวเดียวกัน (โค้ดเดียวกัน ไฟล์ตั้งค่าเดียวกัน) ในหน้าต่างธรรมดา ทับภาพพื้นหลังเดสก์ท็อปหรือภาพที่เลือก:

```
tools\preview\preview.exe [--config Build\x64\Release\data\config.ini] [--image picture.png] [--shot out.png]
```

## ติดตั้ง

1. Build (ด้านล่าง) หรือวางไฟล์ release ในโฟลเดอร์ เช่น `C:\Program Files\DWMLiquidGlass`
2. รัน `DWMLiquidGlass.exe` (จะขอสิทธิ์ administrator)
3. กด **Download symbols**: ไฟล์ symbol สาธารณะของ DWM สำหรับ Windows รุ่นนี้จะถูกโหลดจาก symbol server ของ Microsoft มาไว้ที่ `data\symbols` แล้วบรรทัดสถานะจะบอกว่าหาฟังก์ชันของ DWM เจอกี่ตัว
4. กด **Install** งานตอน sign-in จะเริ่ม host ซึ่งโหลด `DWMLiquidGlassExt.dll` เข้า DWM
5. ปรับ slider แล้วกด **Apply** ปุ่ม **Measured values** คืนค่าที่วัดจากคลิป

| ค่าตั้ง | ความหมาย | ค่าที่วัดได้ |
|---|---|---|
| Frost (blur) | ความเบลอของพื้นหลัง (พิกเซล) | 3 |
| Dark glass | สีเทา 0.124 ทับสิ่งที่อยู่ข้างหลังกี่ % | 72% |
| Light glass | แบบเดียวกันสำหรับโหมดสว่าง (ขาว 0.97) | 61% (ประมาณ) |
| Saturation | ความอิ่มสีของสิ่งที่เห็นผ่านกระจก | 135% |
| Edge light | เส้นแสงบางที่ขอบบน | 19% |

## Build

Visual Studio 2022 ขึ้นไป พร้อม C++ workload และ Windows SDK ส่วน WIL มาจาก NuGet:
`nuget restore DWMBlurGlass.sln` หรือแตก `Microsoft.Windows.ImplementationLibrary 1.0.240122.1` ไว้ใน `packages\` แล้วรัน:

```
build.bat
```

ผลลัพธ์อยู่ใน `Build\x64\Release\` (`DWMLiquidGlass.exe`, `DWMLiquidGlassExt.dll` และ `dbghelp.dll`, `symsrv.dll`
ที่คัดลอกจาก Debugging Tools ของ Windows SDK) และ `tools\preview\preview.exe`

## สิ่งที่เปลี่ยนจาก DWMBlurGlass

รายการเต็มอยู่ใน [README.md](README.md#changes-from-dwmblurglass) สรุปคือ เพิ่มวัสดุ LiquidGlass, ใช้ชื่อของตัวเองทั้งหมด
และไม่ยอมโหลดคู่กับ DWMBlurGlass, แก้จุดเสี่ยงใน DWM (ฟังก์ชันที่หาไม่เจอเคย hook ผิดที่), แก้บั๊กใน effect, เปลี่ยนหน้าตั้งค่าเป็นหน้าต่าง Win32
เล็กๆ และเพิ่มโปรแกรม preview

## License

GNU Lesser General Public License v3.0 เหมือน DWMBlurGlass ดู [COPYING.LESSER](COPYING.LESSER) และ [LICENSE.txt](LICENSE.txt)
DWMBlurGlass เป็นลิขสิทธิ์ของ Maplespe (2023-2025) ค่าของวัสดุมาจาก liquid-glass-windows (MIT)
