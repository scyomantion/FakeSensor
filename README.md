# FakeSensor

This Project is a DLL that can replace the
original dccmtr.dll from a Software that uses
the Spyder 4 or 5 Sensor. After replacement the
software can use the ArgyllCMS so you can use
many other Sensors.

## JVC Projector Calibration Software 14 (Autocal) v2.0

Autocal 14 v2.0 needs a stdcall `dc24mtr.dll` (Spyder PRO interface) instead of `dccmtr.dll`.
See [AUTOCAL14.md](AUTOCAL14.md) for the background, installation, build and tests.

## Dependencies

You need the ArgyllCMS on your Computer

## Disclaimer

I'm not responsible for anything that happens by using this project.
Everything happens at your own risk.

## Howto

Create a backup of the old dccmtr.dll of your software and after that replace it with the dll from this project.
If the software can't load the dll its maybe a x64 / x86 missmatch and you have to use the other one.
Copy the autocal.ini file in the same folder and change the path of the spotread.exe command to the location of your spotread.exe inside ArgyllCMS.
You can get the latest ArgyllCMS from [https://www.argyllcms.com/](https://www.argyllcms.com/).
If you want to test it you can copy & paste the path into a cmd.exe window and check if everything works.

Please note that this project is in alpha status.

## Issues

If there is anything that does not work please raise an issue with and attach a debug.log. The log is written to `%LOCALAPPDATA%\FakeSensor\debug.log`. Set debug=1 in autocal.ini to include the spotread output.

## Download

Download a precompiled Version from [Releases](https://github.com/scyomantion/FakeSensor/releases)

## Impressum

[Impressum](https://banjobyte.com/impressum.html)
