const DEFAULT_CATEGORIES = [
    "همه",
    "سامانه‌های دولتی",
    "خدمات بانکی",
    "بیمه و تأمین اجتماعی",
    "مالیات و امور اقتصادی",
    "سامانه‌های قضایی",
    "آموزش و دانشگاه",
    "خدمات خودرو",
    "ثبت احوال و پست"
];

const DEFAULT_SYSTEMS = [
    { id: 1, name: "پنجره ملی خدمات دولت", url: "https://my.gov.ir", category: "سامانه‌های دولتی" },
    { id: 2, name: "سامانه ثنا (عدل ایران)", url: "https://adliran.ir", category: "سامانه‌های قضایی" },
    { id: 3, name: "تأمین اجتماعی (من)", url: "https://es.tamin.ir", category: "بیمه و تأمین اجتماعی" },
    { id: 4, name: "درگاه ملی خدمات مالیات", url: "https://my.tax.gov.ir", category: "مالیات و امور اقتصادی" },
    { id: 5, name: "سازمان سنجش", url: "https://sanjesh.org", category: "آموزش و دانشگاه" },
    { id: 6, name: "پنجره واحد آموزش و پرورش", url: "https://my.medu.ir", category: "آموزش و دانشگاه" },
    { id: 7, name: "سامانه سخا (پلیس)", url: "https://sakha.epolice.ir", category: "خدمات خودرو" },
    { id: 8, name: "دریافت گواهی کد پستی", url: "https://gnaf2.post.ir", category: "ثبت احوال و پست" },
    { id: 9, name: "ثبت چک صیادی (بانک مرکزی)", url: "https://cbi.ir", category: "خدمات بانکی" }
];

let systems = JSON.parse(localStorage.getItem("javan_systems")) || DEFAULT_SYSTEMS;
let activeCategory = "همه";

function updateDateTime() {
    const now = new Date();
    document.getElementById("clock").textContent = now.toLocaleTimeString("fa-IR", {
        hour: "2-digit",
        minute: "2-digit"
    });
    document.getElementById("jalaliDate").textContent = new Intl.DateTimeFormat("fa-IR-u-ca-persian", {
        weekday: "long",
        day: "numeric",
        month: "long",
        year: "numeric"
    }).format(now);
}
setInterval(updateDateTime, 1000);
updateDateTime();

function renderCategories() {
    const bar = document.getElementById("categoriesBar");
    const select = document.getElementById("siteCategory");
    bar.innerHTML = "";
    select.innerHTML = "";

    DEFAULT_CATEGORIES.forEach(cat => {
        const btn = document.createElement("button");
        btn.className = `cat-chip ${cat === activeCategory ? "active" : ""}`;
        btn.textContent = cat;
        btn.onclick = () => {
            activeCategory = cat;
            renderCategories();
            renderSystems();
        };
        bar.appendChild(btn);

        if (cat !== "همه") {
            const opt = document.createElement("option");
            opt.value = cat;
            opt.textContent = cat;
            select.appendChild(opt);
        }
    });
}

function renderSystems() {
    const grid = document.getElementById("systemsGrid");
    grid.innerHTML = "";

    const filtered = activeCategory === "همه"
        ? systems
        : systems.filter(s => s.category === activeCategory);

    filtered.forEach(site => {
        const card = document.createElement("a");
        card.className = "system-card";
        card.href = site.url;

        const title = document.createElement("div");
        title.className = "system-title";
        title.textContent = site.name;

        const url = document.createElement("div");
        url.className = "system-url";
        url.textContent = site.url.replace(/^https?:\/\//, "");

        const delBtn = document.createElement("button");
        delBtn.className = "delete-site-btn";
        delBtn.textContent = "✕";
        delBtn.title = "حذف سامانه";
        delBtn.onclick = (e) => {
            e.preventDefault();
            systems = systems.filter(item => item.id !== site.id);
            localStorage.setItem("javan_systems", JSON.stringify(systems));
            renderSystems();
        };

        card.appendChild(title);
        card.appendChild(url);
        card.appendChild(delBtn);
        grid.appendChild(card);
    });
}

document.getElementById("searchForm").addEventListener("submit", (e) => {
    e.preventDefault();
    const q = document.getElementById("searchInput").value.trim();
    if (!q) return;

    if (/^(https?:\/\/)?([\w-]+\.)+[\w-]+(\/.*)?$/i.test(q)) {
        window.location.href = q.startsWith("http") ? q : `https://${q}`;
    } else {
        window.location.href = `https://www.google.com/search?q=${encodeURIComponent(q)}`;
    }
});

const themeBtn = document.getElementById("themeToggleBtn");
const savedTheme = localStorage.getItem("javan_theme") || "dark";
document.documentElement.setAttribute("data-theme", savedTheme);
themeBtn.textContent = savedTheme === "dark" ? "☀️" : "🌙";

themeBtn.onclick = () => {
    const current = document.documentElement.getAttribute("data-theme");
    const next = current === "dark" ? "light" : "dark";
    document.documentElement.setAttribute("data-theme", next);
    localStorage.setItem("javan_theme", next);
    themeBtn.textContent = next === "dark" ? "☀️" : "🌙";
};

const sidebar = document.getElementById("sidebar");
document.getElementById("toggleSidebarBtn").onclick = () => sidebar.classList.toggle("collapsed");
document.getElementById("mobileSidebarBtn").onclick = () => sidebar.classList.toggle("collapsed");

document.querySelectorAll(".tool-item[data-url]").forEach(btn => {
    btn.onclick = () => {
        window.location.href = btn.getAttribute("data-url");
    };
});

const modal = document.getElementById("siteModal");
document.getElementById("addSiteModalBtn").onclick = () => modal.classList.remove("hidden");
document.getElementById("closeModalBtn").onclick = () => modal.classList.add("hidden");

document.getElementById("addSiteForm").addEventListener("submit", (e) => {
    e.preventDefault();
    const name = document.getElementById("siteName").value.trim();
    const url = document.getElementById("siteUrl").value.trim();
    const category = document.getElementById("siteCategory").value;

    systems.push({ id: Date.now(), name, url, category });
    localStorage.setItem("javan_systems", JSON.stringify(systems));
    renderSystems();
    e.target.reset();
    modal.classList.add("hidden");
});

document.getElementById("endCustomerSessionBtn").onclick = () => {
    if (confirm("آیا مطمئن هستید؟ تمام کوکی‌ها، تاریخچه و نشست مشتری فعلی پاک خواهد شد.")) {
        if (window.javanBridge && typeof window.javanBridge.clearCustomerSession === "function") {
            window.javanBridge.clearCustomerSession();
        } else {
            alert("درخواست پاک‌سازی ثبت شد.");
        }
    }
};

renderCategories();
renderSystems();
