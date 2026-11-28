# DWMLiquidGlass

วัสดุ Liquid Glass บนแถบชื่อและกรอบหน้าต่างของ Windows

DWMLiquidGlass เป็น**เวอร์ชันดัดแปลงของ [DWMBlurGlass](https://github.com/Maplespe/DWMBlurGlass) ของ Maplespe** (LGPL-3.0)
ใช้วิธีเข้าไปใน Desktop Window Manager แบบเดียวกับ DWMBlurGlass แล้วเพิ่มวัสดุ LiquidGlass ที่ค่ามาจาก
[liquid-glass-windows](https://github.com/retro7/liquid-glass-windows) ซึ่งวัดเทียบกับคลิปอัดหน้าจอ iOS 27 (ตั้ง slider กระจกใกล้ More Clear)

[English](README.md)

> **สถานะ: ทดลอง ขั้นที่ 1** ทดสอบใน DWM จริงแล้วบน Windows 11 build **26300.10075** (28 พ.ย. 2026)
> วัสดุขึ้นบนแถบชื่อแบบดั้งเดิม ทั้งหน้าต่างปกติและขยายเต็มจอ (ตรวจบนภาพที่รู้ว่าข้างหลังเป็นอะไร: ลายทางหลังแถบชื่อกลายเป็นกระจกฝ้าเรียบ
> เหมือนใน `tools\preview`) และ DWM ไม่ล่มตลอดการเปิด ขยาย ย่อ คืนขนาด และปิดหน้าต่าง ทั้งในโหมดสว่างและโหมดมืด
> (รุ่นแรกๆ ใส่วัสดุไว้ในโค้ดส่วนที่ DWMBlurGlass 2.3.1 ไม่ได้ใช้แล้ว ใน DWM จึงออกมาเป็นสีเรียบๆ ไม่เบลอ แก้แล้ว)
> ที่ยังไม่ได้ทดสอบ: ภาพตัวอย่างหน้าต่าง (thumbnail บน taskbar, Alt+Tab) และ Windows รุ่นอื่น
> ควรลองใน virtual machine หรือเครื่องสำรองก่อน
>
> **รุ่น Windows** โค้ดมาจาก DWMBlurGlass 2.3.1 (Windows 10 2004 ถึง Windows 11 24H2) และพอร์ตมาที่ build 26300
> ซึ่ง DWM เปลี่ยนไป (ดู [Build 26300](#build-26300)) หน้าตั้งค่าและ `--install` ตรวจว่าฟังก์ชันของ DWM ที่ build นี้ต้องใช้มีครบใน symbol
> และตัว extension ตรวจใน DWM ก่อนแก้อะไรว่าโครงสร้างข้อมูลตรงกับที่โค้ดใช้ (ทุกหน้าต่างต้องชี้กลับมาที่ข้อมูลของตัวเอง)
> ถ้าไม่ผ่านจะไม่ติดตั้งและไม่แก้อะไรเลย ผลการเริ่มทำงานแต่ละครั้งเขียนไว้ใน `data\extension.log`

## ทำอะไร และไม่ทำอะไร

| | |
|---|---|
| เปลี่ยน | แถบชื่อและกรอบที่ Windows วาดเอง: File Explorer, Notepad, Control Panel, Paint, Task Manager และแอป Win32 แบบดั้งเดิม |
| ไม่เปลี่ยน | แอปที่วาดแถบชื่อเอง (เบราว์เซอร์, VS Code, แอป Store/WinUI ส่วนใหญ่) และเนื้อหาในหน้าต่าง ซึ่งแอปวาดทึบ |
| วัสดุ | เบลอสิ่งที่อยู่หลังหน้าต่าง, เพิ่มความอิ่มสี, ปรับความสว่างของสิ่งที่อยู่ข้างหลังให้เข้ากับสีกระจก (หน้าขาวหลังกระจกมืดจะไม่ทำให้กระจกเป็นสีเทาขุ่น), ผสมสีกระจกทับ, เส้นแสงบางที่ขอบบน, แสงนวลที่ค่อยๆ จางลงจากขอบบน และเลนส์ที่ขอบบน: แถบสูงราว 9 px ที่เบลอน้อยกว่าและบีบภาพข้างหลังเข้าหาขอบ ให้ขอบดูเป็นขอบกระจกหนาที่ใสกว่าและหักเหแสง |
| ยังไม่มี | **การหักเหแบบทีละพิกเซล** Windows.UI.Composition ที่ขั้นนี้ใช้รัน shader ของเราเองไม่ได้ และ transform 2D ของมันรับได้แค่ภาพข้างหลัง (หรือภาพเบลอของมัน) เลนส์จึงเป็นการบีบภาพแบบเท่ากันทั้งแถบ และมีแค่ขอบบน (brush ไม่รู้ความกว้างและความสูงของหน้าต่าง) ไม่ใช่ขอบโค้งที่สะท้อนกลับแบบ liquid-glass-windows ขั้นที่ 2 จะเพิ่มในโค้ดเบลอของ DWM เอง |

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

1. ดาวน์โหลด zip จาก [Releases](https://github.com/retro7/DWMLiquidGlass/releases) (หรือ build เอง ด้านล่าง) แล้วแตกไฟล์ไว้ในโฟลเดอร์ เช่น `C:\Program Files\DWMLiquidGlass`
2. รัน `DWMLiquidGlass.exe` (จะขอสิทธิ์ administrator)
3. กด **Download symbols**: ไฟล์ symbol สาธารณะของ DWM สำหรับ Windows รุ่นนี้จะถูกโหลดจาก symbol server ของ Microsoft มาไว้ที่ `data\symbols` แล้วบรรทัดสถานะจะบอกว่าหาฟังก์ชันของ DWM เจอกี่ตัว
4. กด **Install** งานตอน sign-in จะเริ่ม host ซึ่งโหลด `DWMLiquidGlassExt.dll` เข้า DWM
5. ปรับ slider: ค่าจะถูกบันทึกและใช้ทันทีหลังหยุดเลื่อนครู่หนึ่ง แถบชื่อของหน้าตั้งค่าเองจะแสดงผลให้ดู ปุ่ม **Defaults** คืนค่าเริ่มต้น
   คลิกที่ slider ตรงไหนก็กระโดดไปตรงนั้น ใช้ล้อเมาส์หรือปุ่มลูกศรเลื่อนทีละขั้นได้ (Tab เลื่อนไปมาระหว่างปุ่ม)
   หน้าต่างใช้โหมดสว่าง/มืดและสี accent ตาม Windows

| ค่าตั้ง | ความหมาย | ค่าเริ่มต้น | ที่วัดจาก iOS 27 |
|---|---|---|---|
| Frost (blur) | ความเบลอของพื้นหลัง (พิกเซล) | 12 | 3 |
| Dark glass | สีเทา 0.124 ทับสิ่งที่อยู่ข้างหลังกี่ % | 45% | 72% |
| Light glass | แบบเดียวกันสำหรับโหมดสว่าง (ขาว 0.97) | 35% | 61% (ประมาณ) |
| Saturation | ความอิ่มสีของสิ่งที่เห็นผ่านกระจก | 160% | 135% |
| Edge light | เส้นแสงบางที่ขอบบน | 60% | 19% |
| Even brightness | ดึงความสว่างของสิ่งที่อยู่ข้างหลังเข้าหาสีกระจก โดยคงสีเดิมไว้ (แบบ Acrylic ของ Windows) | 60% | (ไม่มี) |
| Sheen from the top edge | แสงนวลที่จางลงภายใน 20 px จากขอบบน | 18% | (ไม่มี) |
| Lens at the top edge | แถบที่ขอบบนบีบภาพข้างหลังเข้าหาขอบแรงแค่ไหน (100% = เอาภาพจากลึกเข้าไปสามเท่า) ตั้ง 0 เพื่อปิด | 60% | (ไม่มี) |
| Lens width | ความสูงของแถบนั้น (พิกเซล) | 9 | (ไม่มี) |

ค่าเริ่มต้นเลือกด้วยตาใน `tools\preview` บนพื้นหลังที่มีหน้าต่าง ตัวหนังสือ และวอลเปเปอร์ ค่าที่วัดจาก iOS (slider กระจกใกล้ More Clear)
ดูใสบน iOS เพราะมีการหักเหและแสงสะท้อนช่วยให้เห็นว่าเป็นกระจก พอไม่มีการหักเห แถบชื่อจึงเห็นของข้างหลังเกือบชัด และสีเดียวทับเนื้อหาที่ต่างกันมากทำให้กระจกเป็นสีเทาขุ่น

## Build

Visual Studio 2022 ขึ้นไป พร้อม C++ workload และ Windows SDK ส่วน WIL มาจาก NuGet:
`nuget restore DWMBlurGlass.sln` หรือแตก `Microsoft.Windows.ImplementationLibrary 1.0.240122.1` ไว้ใน `packages\` แล้วรัน:

```
build.bat
```

ผลลัพธ์อยู่ใน `Build\x64\Release\` (`DWMLiquidGlass.exe`, `DWMLiquidGlassExt.dll` และ `dbghelp.dll`, `symsrv.dll`
ที่คัดลอกจาก Debugging Tools ของ Windows SDK) และ `tools\preview\preview.exe`

## Build 26300

สิ่งที่ DWM เปลี่ยนระหว่าง 24H2 กับ build 26300 (หาจาก disassembly ของ uDWM.dll 10.0.26300 คู่กับ symbol สาธารณะ) และที่แก้ไว้:

- `CTopLevelWindow::GetBorderMargins` หายไป ขอบของหน้าต่างที่ขยายเต็มจอซึ่งเลยจอออกไปได้จาก `GetFrameMaximizedClipMargins` แทน
- `SetDirtyChildren` ย้ายไปเป็น `CContainerVisual::SetDirtyChildren` (DWMBlurGlass หาด้วยชื่อ `CContainerVisual` เฉยๆ ซึ่งไม่มีแล้ว ถ้าเรียกจะล่มทุกหน้าต่าง)
- `CVisual::SetSize` มีสองแบบ `(int, int)` กับ `(const SIZE*)` จึงระบุแบบหลังด้วยชื่อเต็ม
- `CWindowData` ใช้ layout แบบ 26100.7171: โหมดมืดที่ byte 741 ค่า non-client ที่ 736
- `CVisual` เก็บขนาดที่ +0x48 และ inset ที่ +0x50
- `CText`, `CCustomBlur` และอีกหลายตัวหายไป แต่ใช้แค่ก่อน Windows 11 / 22H2 ตาราง `g_hookFunNeeds` ใน `DefFunctionList.h` บอกว่า build ไหนต้องใช้ฟังก์ชันไหน
- ส่วนอื่นตรวจแล้วว่าไม่เปลี่ยน: visual ของ `CTopLevelWindow`, `CDesktopManager`, รายการหน้าต่าง, `CLegacyNonClientBackground`, `CAccent` และ signature ของทุกฟังก์ชันที่ hook

## สิ่งที่เปลี่ยนจาก DWMBlurGlass

รายการเต็มอยู่ใน [README.md](README.md#changes-from-dwmblurglass) สรุปคือ เพิ่มวัสดุ LiquidGlass, ใช้ชื่อของตัวเองทั้งหมด
และไม่ยอมโหลดคู่กับ DWMBlurGlass, แก้จุดเสี่ยงใน DWM (ฟังก์ชันที่หาไม่เจอเคย hook ผิดที่), แก้บั๊กใน effect, เปลี่ยนหน้าตั้งค่าเป็นหน้าต่างของเราเองที่วาดด้วย
Direct2D แบบ Windows 11 (สว่าง/มืด, สี accent, slider ที่คลิกแล้วไปตรงนั้น, ใช้ค่าทันที), เพิ่มโปรแกรม preview, พอร์ตไป build 26300 และแก้บั๊กของ DWMBlurGlass ที่มีผลทุก build: `class_method_cast` เก็บ address
ไว้ในตัวแปร static ทำให้ฟังก์ชันที่ signature เหมือนกันเรียกผิดตัว, ตอน extension ไม่ยอมเริ่มทำงานมันทำให้ DWM ล่ม
(`FreeLibrary` แล้วรันต่อ), "หลอก" ค่า system backdrop ผิด object และ `GetTitlebarGeometry` อ่านผ่าน null pointer เมื่อหน้าต่างไม่มี
visual พื้นหลังแบบเก่า (DWM ล่มได้)

## License

GNU Lesser General Public License v3.0 เหมือน DWMBlurGlass ดู [COPYING.LESSER](COPYING.LESSER) และ [LICENSE.txt](LICENSE.txt)
DWMBlurGlass เป็นลิขสิทธิ์ของ Maplespe (2023-2025) ค่าของวัสดุมาจาก liquid-glass-windows (MIT)
