@echo off
if not exist C:\Users\johnm\mockout mkdir C:\Users\johnm\mockout
"C:\Program Files\Google\Chrome\Application\chrome.exe" --headless=new --disable-gpu --hide-scrollbars --window-size=%3,%4 --virtual-time-budget=4000 --screenshot=C:\Users\johnm\mockout\%2.png file:///C:/Users/johnm/mockups/%1.dc.html
echo EXIT=%ERRORLEVEL%
