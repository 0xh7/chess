# شطرنج

محرك شطرنج بسيط مكتوب بلغه  C من دون أي مكتبات خارجيه.

## المميزات

- يدعم النقلات بصيغة الإحداثيات مثل `e2e4` و`e2 e4`
- يدعم صيغة SAN مثل `Nf3` و`O-O` و`exd8=Q`
- يدعم `undo` وسجل النقلات عبر `history`
- يدعم عرض Unicode أو ASCII

## البناء

باستخدام `make`:

```sh
make
./build/chess
```

باستخدام `CMake`:

```sh
cmake -S . -B cmake-build
cmake --build cmake-build
./cmake-build/chess
```

## التشغيل

امثله على نقلات :

```text
e2e4
e2 e4
Nf3
O-O
exd8=Q
```

الاوامر المتاحه داخل اللعبه بلنسخه الحاليه:

```text
undo
history
q
```

## وضع ASCII

لتشغيل النسخه الاصليه بدون رموز  Unicode:

```sh
CHESS_ASCII=1 ./build/chess
```

## هيكل المشروع

## الترخيص

هذا المشروع مرخص تحت `GNU GPL v3` راجع ملف `LICENSE`.
