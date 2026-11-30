@echo off

@REM Builds every PFB_BUILDS entry (php-fb-config.bat) as TS and NTS, x64 and x86.
call %~dp0php-fb-config.dist.bat
if exist %~dp0php-fb-config.bat call %~dp0php-fb-config.bat

setlocal enabledelayedexpansion
for %%p in (%PFB_BUILDS%) do (
    for /f "tokens=1,2" %%a in (%%p) do (
        set php_vers=%%a
        set cpp_vers=%%b
        call %~dp0php-fb-build.bat !php_vers! !cpp_vers! 1 x64 || exit %ERRORLEVEL%
        call %~dp0php-fb-build.bat !php_vers! !cpp_vers! 0 x64 || exit %ERRORLEVEL%
        call %~dp0php-fb-build.bat !php_vers! !cpp_vers! 1 x86 || exit %ERRORLEVEL%
        call %~dp0php-fb-build.bat !php_vers! !cpp_vers! 0 x86 || exit %ERRORLEVEL%
    )
)
endlocal
