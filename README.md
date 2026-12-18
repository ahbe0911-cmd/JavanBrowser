# Javan Browser

مرورگر اختصاصی کافی‌نت مبتنی بر Chromium Embedded Framework (CEF) و C++20 برای Windows 10 و Windows 11 نسخه 64 بیتی.

## نسخه 1.2.0

- اجرای خودکار پنجره در حالت Maximize متناسب با فضای کاری مانیتور
- معماری دو BrowserView مستقل: محتوای سایت در بخش اصلی و پنل خدمات ثابت در سمت راست
- صفحه شروع Google-first با جستجوی مستقیم و تشخیص آدرس وب
- دسته‌بندی عمودی سامانه‌ها در سایدبار راست با میانبرهای رنگی
- بازکردن سامانه‌ها در محتوای اصلی بدون جایگزینی سایدبار
- فونت محلی Vazirmatn با بسته‌بندی WOFF2 و TTF در خروجی ویندوز
- اصلاح مسیرهای Cache و مدیریت چرخه عمر چند BrowserView
- حفظ نشانک‌ها، بازدیدهای اخیر، افزودن/ویرایش/حذف سامانه‌ها و پشتیبان‌گیری
- عدم افزودن رابط مدیریت افزونه‌ها در این مرحله

## ساخت خودکار ویندوز

با Push به شاخه main، GitHub Actions نسخه Portable و نصب‌کننده را می‌سازد. خروجی‌ها در بخش Artifacts همان اجرای Workflow قرار می‌گیرند.

برای انتشار Release، تگ نسخه را ایجاد کنید:

    git tag v1.2.0
    git push origin v1.2.0

## نکته سازگاری

این نسخه از CEF با Chrome Runtime استفاده می‌کند. سازگاری افزونه‌های Chrome و سرویس‌های وب باید در محیط واقعی و با افزونه‌های موردنیاز هر کافی‌نت آزموده شود؛ صرف استفاده از Chrome Runtime به معنی تأیید کامل همه افزونه‌ها نیست.


## Chrome extension compatibility (Phase 9)

The application embeds CEF with Chrome runtime style and custom Views chrome. This does not establish Chrome Web Store compatibility. The Windows workflow currently selects the latest stable CEF dynamically. Before enabling extension installation, verify the exact CEF version, supported extension loading mechanism, Manifest V3 service workers, extension UI, permissions and isolation between customer sessions. Do not advertise Web Store installation or expose an installer until these tests pass. Never share extension storage or permissions between cafe customers by default.
