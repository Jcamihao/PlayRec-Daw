@echo off
if not exist C:\Users\johnm\mockout mkdir C:\Users\johnm\mockout
"C:\Program Files\Google\Chrome\Application\chrome.exe" --headless=new --disable-gpu --hide-scrollbars --window-size=%3,%4 --virtual-time-budget=15000 --screenshot=C:\Users\johnm\mockout\%2.png "%5"
echo EXIT=%ERRORLEVEL%
