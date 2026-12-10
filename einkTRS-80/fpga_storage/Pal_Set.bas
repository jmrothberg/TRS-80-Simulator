10 REM PAL_SET - assign any of 20 mixes to palette cans 0..15
20 REM Each can has its own R,G,B (0..15). COLOR n uses can #n.
30 REM This program only remixes cans; it does not add a 17th can.
40 DIM R(20),G(20),B(20)
50 FOR I=1 TO 20: READ R(I),G(I),B(I): NEXT I
60 CLS: PRINT "PAL_SET: 16 cans (0-15), 20 mixes (1-20)"
70 PRINT "Primaries: 2=RED 3=GREEN 4=BLUE"
80 PRINT "Also: 1=blk 5=yel 6=mag 7=cyn 8=wht ..."
90 PRINT "9=org 10=lime 11=sky 12=pnk 13=gry"
100 PRINT "14=dred 15=dgrn 16=phos 17=brn"
110 PRINT "18=lred 19=lgrn 20=lblu"
120 PRINT
130 INPUT "Can 0-15 (99=end)"; S
140 IF S=99 THEN END
150 IF S<0 OR S>15 THEN PRINT "Can must be 0..15": GOTO 130
160 INPUT "Mix 1-20"; C
170 IF C<1 OR C>20 THEN PRINT "Mix must be 1..20": GOTO 160
180 REM Pack RGB into one word, then two POKE bytes for this can
190 A=46256+2*S
200 V=R(C)*256+G(C)*16+B(C)
210 POKE A, V AND 255
220 POKE A+1, INT(V/256)
230 COLOR S,0: CLS
240 PRINT "Can";S;" <- mix";C;" R";R(C);" G";G(C);" B";B(C)
250 PRINT "Text + SET use can";S;" now"
260 SET(20,10,S): SET(21,10,S): SET(22,10,S)
270 GOTO 120
280 REM ---- 20 mixes: R,G,B each 0..15 ----
290 DATA 0,0,0: REM 1 black
300 DATA 15,0,0: REM 2 RED primary
310 DATA 0,15,0: REM 3 GREEN primary
320 DATA 0,0,15: REM 4 BLUE primary
330 DATA 15,15,0: REM 5 yellow
340 DATA 15,0,15: REM 6 magenta
350 DATA 0,15,15: REM 7 cyan
360 DATA 15,15,15: REM 8 white
370 DATA 15,8,0: REM 9 orange
380 DATA 8,15,0: REM 10 lime
390 DATA 0,8,15: REM 11 sky
400 DATA 15,0,8: REM 12 pink
410 DATA 8,8,8: REM 13 gray
420 DATA 12,0,0: REM 14 dark red
430 DATA 0,12,0: REM 15 dark green
440 DATA 3,15,3: REM 16 phosphor (boot green)
450 DATA 8,4,0: REM 17 brown
460 DATA 15,6,6: REM 18 light red
470 DATA 6,15,6: REM 19 light green
480 DATA 6,6,15: REM 20 light blue
