(() => {
  const sidebar = new URLSearchParams(location.search).get("view") === "sidebar";
  const nav = document.querySelector((sidebar ? ".sidebar-root" : ".home-root") + " .messengers");
  const services = [
    ["روبیکا", "web.rubika.ir", "#ad92ff", "M12 2 21 7v10l-9 5-9-5V7z M3 7l9 5 9-5 M12 12v10"],
    ["شاد", "web.shad.ir", "#50e2bb", "M2 9l10-5 10 5-10 5z M6 11v6q6 5 12 0v-6 M22 9v7"],
    ["ایتا", "web.eitaa.com", "#ffb366", "M3 10 22 3l-6 18-5-7-8-4z M11 14 22 3"]
  ];
  for (const [name, domain, color, path] of services) {
    const button = document.createElement("button");
    button.style.setProperty("--service", color);
    button.title = "باز کردن " + name + " در " + domain;
    button.innerHTML = `<svg aria-hidden="true" viewBox="0 0 24 24"><path d="${path}"/></svg>
      <span>${name}<small dir="ltr">${domain}</small></span><i aria-hidden="true">↖</i>`;
    button.onclick = () => {
      const url = "https://" + domain + "/";
      if (window.javanBridge?.navigateMain) window.javanBridge.navigateMain(url);
      else if (!sidebar) location.assign(url);
      else {
        const toast = document.getElementById("toast");
        toast.textContent = "ارتباط با پنجره اصلی برقرار نیست.";
        toast.classList.add("show");
        setTimeout(() => toast.classList.remove("show"), 2500);
      }
    };
    nav.append(button);
  }
})();
