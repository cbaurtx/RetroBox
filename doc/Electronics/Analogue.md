# Output
PCM5102a: 2.1Vrms, 1k&Omega; impedance

Datasheet recommendes low pass at output with R=470&Omega; and C=2.2nF. This is the output used for circuit of retrobox.

To reduce the line level to the -10dBV of consumer electronics and to create a mono signal a voltage divider with three resistors is used. -10dBV equals 0.316Vrms.
So we use two resistors with 1.5k&Omega; from output to the amplifier input and 330&Omega; from the amplifier input to ground.

After testing, 1k&Omega; was selected, as this seems to produce
the right level.





 
