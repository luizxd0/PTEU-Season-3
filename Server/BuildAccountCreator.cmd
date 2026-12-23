@echo off
cd /d "%~dp0.."
if not exist Server-Files mkdir Server-Files
"%WINDIR%\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /target:winexe /optimize+ /out:Server-Files\AccountCreator.exe Server\AccountCreator.cs
