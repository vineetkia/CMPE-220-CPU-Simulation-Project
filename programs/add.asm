; add.asm
; Program 1: add two numbers (5 + 7 = 12).
; Written directly in our SPARTAN-16 assembly, with no C first.
; We turned it into binary by hand. The binary is in src/programs.c.

        LD   R1, a          ; R1 = a
        LD   R2, b          ; R2 = b
        ADD  R3, R1, R2     ; R3 = R1 + R2
        ST   R3, c          ; c = R3
        OUT  R3             ; print R3
        HALT                ; stop

a:      5                   ; data
b:      7
c:      0
