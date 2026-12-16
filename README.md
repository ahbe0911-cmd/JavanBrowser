# Javan Browser

مرورگر اختصاصی کافی‌نت مبتنی بر **Chromium (CEF Chrome Runtime)** و زبان **C++20** برای ویندوز ۱۰ و ۱۱ (۶۴ بیتی).

## امکانات پیاده‌سازی‌شده
- موتور Chromium با `CEF_RUNTIME_STYLE_CHROME` و پشتیبانی از افزونه‌های Chrome (Manifest V3)
- داشبورد اختصاصی (New Tab) و سایدبار هوشمند با فونت **Vazirmatn**، تاریخ شمسی، حالت شب/روز و دسته‌بندی سامانه‌های کافی‌نت
- پروفایل ایزوله برای هر مشتری (`CefRequestContext`) با دکمه **پایان کار مشتری و پاک‌سازی**
- پایگاه داده داخلی **SQLite3** به همراه رمزگذاری اطلاعات حساس با **Windows DPAPI**
- موتور تکمیل خودکار فرم مشتریان (`AutofillEngine`) بدون دستکاری فیلدهای رمز عبور
- ساخت خودکار نسخه پرتابل (`.zip`) و فایل نصب ویندوز (`JavanBrowser-Setup-v1.0.0.exe`) با **GitHub Actions** و **Inno Setup**

## نحوه ساخت نسخه اجرایی (EXE) در گیت‌هاب
1. محتویات پوشه `JavanBrowser` را در یک مخزن گیت‌هاب Push کنید.
2. وارد تب **Actions** شوید تا ورک‌فلو `Build & Release Javan Browser (Windows x64)` به‌صورت خودکار اجرا شود.
3. برای انتشار در بخش **Releases**:
   ```bash
   git tag v1.0.0
   git push origin v1.0.0
   ```
