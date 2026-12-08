# Export Market Finder

**F.I.Sh:** Achilov Jasur
**Guruh:** SRM003-2
**Mavzu:** Export Market Finder — eksport bozorlarini parallel baholash (C, fork + pipe + pthread)
**Fan:** Operatsion tizimlar, 4-topshiriq

## Qisqa tavsif

Dastur CSV fayldagi mamlakatlar (talab, bojxona tarifi, logistika, raqobat, o'sish ko'rsatkichlari) bo'yicha
eksport uchun eng qulay bozorlarni topadi va reyting tuzadi.

Bozorlar bir nechta **jarayon** o'rtasida bo'linadi, har bir jarayon ichida esa bir nechta **thread** ballarni hisoblaydi.
Natijalar **pipe** orqali ota jarayonga qaytariladi, ota jarayon ularni saralab, `report.txt` ga yozadi.

## Ishlatilgan OS tushunchalari

| Tushuncha | Qayerda |
|-----------|---------|
| `open`, `read`, `write`, `close`, `fstat` | CSV ni o'qish, `report.txt` ni yozish |
| `fork()` | Har bir bo'lak uchun alohida bola jarayon |
| `pipe()` | Bola → ota ma'lumot uzatish (IPC) |
| `waitpid()` | Bolalarni kutish, chiqish kodini tekshirish |
| `pthread_create/join` | Jarayon ichida parallel hisoblash |
| `pthread_mutex` | Umumiy hisoblagichni (`done_count`) himoyalash |

## Ball formulasi

```
ball = 0.35*talab + 0.25*o'sish + 0.15*(100-logistika) + 0.15*(100-raqobat) + 0.10*tarif_balli
```

## Talablar

Linux yoki macOS (yoki Windows'da **WSL**), `gcc` va `make`. `fork()` Windows'ning o'zida ishlamaydi, shuning uchun WSL ishlating.

Ubuntu/WSL: `sudo apt install build-essential`

## Ishga tushirish

```bash
make
./export_finder data/markets.csv 4 5
# yoki
make run
```

Argumentlar: `./export_finder [fayl.csv] [jarayonlar_soni] [top_soni]`

## Fayllar

- `main.c` — dastur kodi
- `data/markets.csv` — namunaviy bozor ma'lumotlari (o'quv maqsadida shartli qiymatlar)
- `Makefile` — kompilyatsiya (`make`, `make run`, `make clean`)

## Eslatma

CSV dagi qiymatlar real statistika emas, o'quv uchun taxminiy. O'z ma'lumotlaringizni qo'shishingiz mumkin
(format: `country,demand,tariff,logistics,competition,growth`).

## Namuna natija

```
Export Market Finder: 16 ta bozor, 4 ta jarayon

Eng yaxshi 5 ta bozor:
#    Mamlakat           Ball
1    Qozogiston         71.88
2    BAA                68.00
3    Hindiston          66.25
4    Turkiya            65.50
5    Rossiya            65.03
```

## Talablar

Linux/macOS/WSL, `gcc`, `make`. (Windows'da oddiy CMD emas, WSL ishlating, chunki `fork()` faqat POSIX tizimlarda bor.)
