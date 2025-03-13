SDL 2 Ported to IRIX
====================

As of 03/12/2025 we are at parity with SDL 2.0.14. Our goal is to meet at 2.0.24 or later

Changes and Scope
=================

In order to accomodate IRIX, the following changes have been made:

1. Add an IRIX dmedia sound backend. This is courtesy of Axatax. 

2. Fix various issues with MIPSPro, including adding a CLOCK_MONOTONIC definition (CLOCK\_SGI\_CYCLE)

3. Refactor the makefile and configure for IRIX. 

4. Add missing functions from GLEW and other GL projects. 


Current Status
==============

As stated above, the repo reflects 2.0.14. We'll be rebasing it off 2.0.24 in the near future. 

Roadmap
=======

Add sndio backend support to IRIX. sndio is excellent. 

Ensure all SDL programs using OpenGL work as expected. 

Credits
=======

90% of the job was done by Axatax porting 2.0.9. I just hurried it along. 
