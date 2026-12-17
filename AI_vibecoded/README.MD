
Ok. Made few concessions.

BETA v.0.01  16.12.2026
---------------------------------

This is pure vibecoded ported .java version.
Various AIs were used.

Disclaimer: use it on Your own risk

Maybe it damages FoxPro files. I don't know. But there was obvious (to me) work to be done to make it usable for python (and maybe Lua later).
So, I am doing it.
It is not a multi-user database in a usual way, it is for my calculations (index,seek,count,sort).


foxdbf.h - the ported version of this .java project + CDX writing + PACK, REINDEX, ERASE

1) foxdbf.c contain some samples inside, so it is for C programming.

2) Here is usage for python:
(currently foxdbf.so library for linux)

You can test it on [Colab](https://colab.research.google.com/drive/15Y2onxS3MYCHEelwxPvcvMtrvhZQUISj?usp=sharing)

3) Windows DLL library foxdbf.dll (64 bit)

Open Win64 folder and look for .bat files - these are samples for python and lua.

