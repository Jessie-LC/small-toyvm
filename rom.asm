ldri $A 0x48 ; Load H into register A
ldri $B 0x65 ; Load e into register B
ldri $C 0x6C ; Load l into register C
ldri $D 0x6C ; Load l into register D
mvra 0x1F $A ; Move register A to output char 0
mvra 0x20 $B ; Move register B to output char 1
mvra 0x21 $C ; Move register C to output char 2
mvra 0x22 $D ; Move register D to output char 3
ldri $A 0x6F ; Load o into register A
ldri $B 0x0A ; Load LF into register B
mvra 0x23 $A ; Move register A to output char 4
mvra 0x24 $B ; Move register B to output char 5
trap 0 ; Halt program
