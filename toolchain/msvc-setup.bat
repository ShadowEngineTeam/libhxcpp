setlocal
@if exist "%HXCPP_MSVC%\vcvars32.bat" (
	@call "%HXCPP_MSVC%\vcvars32.bat"
	@echo HXCPP_VARS
	@set
	exit
) else if exist "%HXCPP_MSVC%\vsvars32.bat" (
	@call "%HXCPP_MSVC%\vsvars32.bat"
	@echo HXCPP_VARS
	@set
	exit
)
@rem The x86-hosted compiler runs out of memory once enough files share a vc.pdb, so 64-bit Windows uses the x64-hosted one.
@rem msvc_host_arch is x86 on ARM64 machines, where Windows 10 cannot run x64 programs
@set "host=x86"
@if exist "%SystemRoot%\SysWOW64" if /i not "%msvc_host_arch%"=="x86" set "host=amd64"
@set "vswhere=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
@set InstallDir=
@if exist "%vswhere%" for /f "usebackq tokens=*" %%i in (`"%vswhere%" -latest -prerelease -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do @set "InstallDir=%%i"
@if exist "%vswhere%" (
	@if exist "%InstallDir%\Common7\Tools\VsDevCmd.bat" (
		@call "%InstallDir%\Common7\Tools\VsDevCmd.bat" -host_arch=%host% -arch=x86 -app_platform=Desktop -no_logo
		@echo HXCPP_VARS
		@set
		exit
	) else (
		echo Warning: Could not find Visual Studio VsDevCmd
	)
)
@if exist "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" (
	@call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -host_arch=%host% -arch=x86 -app_platform=Desktop -no_logo
	@echo HXCPP_VARS
	@set
) else if exist "C:\Program Files (x86)\Microsoft Visual Studio\2017\Community\Common7\Tools\VsDevCmd.bat" (
	@call "C:\Program Files (x86)\Microsoft Visual Studio\2017\Community\Common7\Tools\VsDevCmd.bat" -host_arch=%host% -arch=x86 -app_platform=Desktop -no_logo
	@echo HXCPP_VARS
	@set
) else if exist "%VS140COMNTOOLS%\vsvars32.bat" (
	@call "%VS140COMNTOOLS%\vsvars32.bat"
	@if defined HXCPP_WINXP_COMPAT (
		@setlocal enabledelayedexpansion
		@set "INCLUDE=%ProgramFiles(x86)%\Microsoft SDKs\Windows\7.1A\Include;!INCLUDE!"
		@set "PATH=%ProgramFiles(x86)%\Microsoft SDKs\Windows\7.1A\Bin;!PATH!"
		@set "LIB=%ProgramFiles(x86)%\Microsoft SDKs\Windows\7.1A\Lib;!LIB!"
		@set HXCPP_XP_DEFINE=_USING_V140_SDK71_
	)
	@echo HXCPP_VARS
	@set
) else (
	echo Warning: Could not find environment variables for Visual Studio
)
