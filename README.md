# DeltaVR

DeltaVR is a open-source headset with its own controllers made for pcvr, with smaller optics than normal fresnels, custom pcbs and 2 cameras for slam tracking

> please check old_README, this is a short version as requested by "Unknown Gamer", a hackclub reviewer from thirdspace

### our headset:

![hmd back render](https://github.com/oxy-2/deltavr/blob/main/docs/readme%20images/headset_back.png?raw=true)

### our pcbs:

![hmd pcb](https://github.com/oxy-2/deltavr/blob/main/docs/readme%20images/hmd%20pcb%20kicad.png?raw=true)

![controller pcb](https://github.com/oxy-2/deltavr/blob/main/docs/readme%20images/controller%20pcb%20front.png?raw=true)

Being a tiny bit more technical I and later my 2 friends worked on making an open-source, lightweight PCVR headset built  to be a step up from the hadesvr headset while being more oriented towards technical users.

It's almost all custom boards and hardware aside from the microcontroller, cameras and screens, other than that its all custom and everything is 3d printable aside from the lenses and linear rods btw.

The overarching goal of deltavr was like just a really good headset with inside out SLAM tracking and constellation tracked controllers with  analog triggers on our custom controllers, all under 500** if you have the tools (we got all the way down to 390* actually!)

Oh also in the repo if you wanna see like logs we wrote for every week of the project while in thirdspace then check the /obsidianfiles/ directory, it has all the week folders and hopefully lol well written logs made by all of us with no AI for writing cuz its a tool and that would be stinky.


And lastly heres the Youtube video we made abt the project <3

https://youtu.be/ISufVPaX-EE


---


## Table of Contents

- [Features](##features)
    
- [Hardware Overview](##hardware-overview)
    
    - [Headset](###headset)
        
    - [Controllers](###controllers)
        
    - [Optics](###optics)
        
    - [Communication](###communication)
        
    - [PCBs](###PCBs)
        
- [Design Decisions](##design-decisions)
	
	- [Cameras](###Cameras)
		
	- [Wireless Communication](###Communication-Wireless)
	    
	- [Optical System](###Optical-System)
		
	- [Mechanical Design](###Mechanical-Design)
	    
- [Firmware](##firmware)
    
- [Assembly](##assembly)
    
- [Bill of Materials](##bill-of-materials)
    
- [Development Status](##development-status)
    
- [Known Issues](##known-issues)
    
- [Project Links](##project-links)
    
- [Credits](##credits)
    
- [License](##license)



---

## Features


- SLAM tracking with 2 OV9281 cameras mounted on the hmd

- custom hmd pcb, mostly smd except the mcu to make it not too hard or need a microscope

- pseudo pancake optics with 2x fresnels per eye giving better dimensions for just 20 euros total

- a similar ipd acommidation to that of stuff like the quest 3

- made to be printed so its split into parts that u can print out of asa and tpu-lw and just glue or melt at the edge together

- compatability with steamvr so you can play most pcvr games perfectly fine

- custom controllers as a part of the project unlike other projects with 3rd party controllers

- high quality imus and mcus, LSM6DSV16Xs and nRF52840s respectively

- tmr joysticks so they never drift and use less battery

- 2 hall effect triggers per controller with an actual analog range for inputs 

- ir constellations to track our controllers

- NRF24L01 on nordic's esb protocol for good range and battery also u.fl support if you want

- under 500* euros if you own the tools, we got all the way down to 390** (excluding vat and taxes and tools) euros



> note: deltavr is still and will for a while still be in development, some of these features aren't ready but all listed are being worked on, also in the future there could be more features.

---

## Hardware-Overview

Below is a overview of all the hardware specifications of the headset and such, again tho feel free to check the old_README.md file for more thorough explanations.

---
### Headset

The headset uses OV9281 cameras  for SLAM tracking, the cameras and main hmd pcb all connect back to the headset over a usb 3.2 gen 2 hub or individual cables, each of the controllers and the headset pcb have have their own imu and a radio module.

The mechanical design is mainly 3d printed with the exception of 2 5mm diameter stainless steel linear rods, other than that its all asa and tpu-lw for felxible or cushion parts.

![hmd front cad](https://github.com/oxy-2/deltavr/blob/main/docs/readme%20images/hmd%20front%20cad.png?raw=true)
![headset inside shell cad](https://github.com/oxy-2/deltavr/blob/main/docs/readme%20images/headset%20inside%20cad.png?raw=true)

---
### Controllers

The DeltaVR controllers are similar to the headset pcb just they have a tracking constellation and a mosfet to run em, and like a joystick, triggers and buttons, also the controllers use the same radio module as the main pcb, and both use NRF ESB.

> The tmr sticks and hall effect triggers are there to provide reliable analog input while not dealing with the issues of traditional potentiometer based triggers and sticks like stick drift and general wear.

---

### Optics

We decided on a pair of pseudo pancake lenses, they allow us to offer optics that take a lot less space than normal fresnel lenses while still providing decent visual quality and only costing the price of 2 pairs of fresnels.

The main reason above all others we went for pseudo pancakes was to have a cheap and also compact optical system, because making a lighter headset means longer sessions are more comfortable, we cant make a bigscreen beyond but something to be maybe similar to a quest 3 or pico 4 was our goal.

![hmd detailed lens cad](https://github.com/oxy-2/deltavr/blob/main/docs/readme%20images/lens%20detail%20cad.png?raw=true)

---

### Communication

Since only the headset's pcb is wired into the pc that means that the controllers need to communicate with the hmd's pcb and tell it where they are according to the imus along with data about user inputs, the syncing of the led flashes with the cameras on the headset and other stuff like battery data, so we wouldn't want to have wires to the controllers so we have them wireless and they use the nRF ESB (Enhanced Shock-Burst) protocol to communicate with the headset efficiently and in a way that doesnt drain too much battery.

---

### PCBs

Ima cut it short, i spent a pretty long while figuring out what i wanted and designing the pcbs as that and figuring out a list of parts was what i did first, anyways i used the LSMD6SV16X imu, the gt-24 smd version of the nrf24l01, for the leds which are generic ir leds, i used a irlz44n mosfet, as for the triggers they use SS49E hall effect sensors and the buttons are generic and the joystick is a ginfull tmr stick.

here are the schematics:

![hmd pcb schematic](https://raw.githubusercontent.com/oxy-2/deltavr/779e005105eff8844ef0ba302d08cff9e9efcb2a/docs/readme%20images/hmd%20schem.svg)

![controller pcb schematic](https://raw.githubusercontent.com/oxy-2/deltavr/779e005105eff8844ef0ba302d08cff9e9efcb2a/docs/readme%20images/controller%20schem.svg)



---

## Design-Decisions

A run down of all the reasons of the things that were picked and why they were, etc.


---

### Cameras

The OV9281 cameras they were our only real option for 120fps global shutter cameras we can actually buy at anywhere near a reasonable price, again if you want a better explanation of anything, check the old_README file.


---

### Wireless-Communication


It's the same communication thing that smolslimes from slimevr use or the butterfly trackers, its called enhanced shock burst and is a proprietary data transfer protocol made by nordic, its very very efficient on battery, but not great on range but its okay cuz your controllers are always at your hands and also i added a mifa radio module, anyways i picked it cuz i have experience with slimevr and the mcu supports it and its a good protocol.


---

### Optical-System


Pancake lenses like real ones are very expensive, fresnels arent, u can stack fresnels in a way to make them work as pseudo pancakes, this idea was first seen made by a guy named WalkerDev, check out the article [here](https://hackaday.io/project/187343-the-psuedopancakes).

>*this section was massively cut, check the old_README file for more details.


---

### Mechanical-Design


ASA is very durable and good so i chose it for the main body and TPU-LW lets me do a lot in diff hardness by printing with different temps, hence why i chose them, for the sliders i use linear rods, they are most efficient and a 3d printed rod will be shit.


---

## Firmware


So firmware, we are actively working on is as I'm writing this, its just very hard, we have decided to use renode, renode is amazing but we aren't very good at using it or we are still learning lol, anyways also we are using the Visual System Designer too which is sum i set up but it has like absolutely ZERO documentation as far as i have seen.

update: the actual nice!nano firmware for the headset and both controllers is up in [`firmware/`](./firmware/README.md) now, all three compile to `.uf2` files already and are just waiting on the boards to get tested irl.


---

## Assembly


we have a youtube video for the headset and one for the controllers:
https://youtu.be/DRMIoG74i-c (hmd assembly)
https://youtu.be/Ryy1qyBSe_g (controller assembly)


---

## Bill-of-Materials


check out the BoM folder in the root of the repo.


---

## Development-Status


rn we are done with all modelling and such and are just waiting for like the money to build a proto to do like firmware and software.


---

## Known-Issues


None we know of.


---

## Project-Links


You can check me, oxy-2 out on my site at [oxygenated.uk]( https://www.oxygenated.uk) and you can check out my friend grand at [nesaule.dev](https://nesaule.dev) and you can see the work i did with stardance [here](https://stardance.hackclub.com/projects/26318) and lastly heres our repo on github, [deltavr](https://github.com/oxy-2/deltavr) 

>*btw if you're a reviewer you don't need to read anything below here, its just credits and license and stuff

---

## Credits


This project was made firstly by me oxy-2 and also my 2 friends helped out for the thirdspace program, so big thanks to grand and john!

This project was inspired by the Quest 3 made by Meta, the Bigscreen Beyond and HadesVR also a couple other small things i can't really remember, we wrote most our code ourselves and modeled everything ourselves according to the design i made so its not stolen.

Other than that we used tools like renode, blender, onshape and kicad along side very common programming languages like C, C++, Python and C#.

And lastly but certainly not least a MASSIVE thanks to [Hack Club](https://hackclub.com/) they really are what let me make this project, with the rewards for the programs I've worked with motivating me to work on this as my dream project and in general they are a very awesome bunch of people and ill always be thankful to have had worked with them <3


---

## License


#### Legal Notice

Copyright (c) 2026 oxy-2 and the DeltaVR Project Contributors.

This repository is distributed under a split-licensing model. All custom software, tracking scripts, and firmware components are licensed under the GNU General Public License v3.0 (GPL-3.0). All custom schematic diagrams, KiCad layouts, 3D printable enclosures, and hardware manufacturing files are licensed under the CERN Open Hardware Licence Version 2 - Strongly Reciprocal (CERN-OHL-S v2). Handwritten engineering documentation and Obsidian notes are licensed under Creative Commons Attribution-ShareAlike 4.0 International (CC BY-SA 4.0).

This project is provided "as is" without warranty of any kind, express or implied. For full path breakdowns and legal terms, see the root LICENSE file.



---





made with love.
by oxy


