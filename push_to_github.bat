@echo off
cd /d "%~dp0"
echo ================================================
echo  Pushing STM32 Desktop Pet (FreeRTOS) to GitHub
echo  Repo: https://github.com/fffly4u/stm32-deskpet-freertos-rework
echo ================================================
echo.
echo First run: a GitHub login window will pop up.
echo Please sign in to your GitHub account (fffly4u).
echo.
git push -u origin main
echo.
if %ERRORLEVEL%==0 (
  echo SUCCESS! Your project is now on GitHub.
  echo https://github.com/fffly4u/stm32-deskpet-freertos-rework
) else (
  echo FAILED. Check the message above.
  echo Tip: make sure the repo is empty and you logged in with the fffly4u account.
)
echo.
pause
