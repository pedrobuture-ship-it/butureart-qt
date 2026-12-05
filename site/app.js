// Site do ButureArt: idioma (PT/EN), e-mail montado aqui, e botões de copiar (e-mail, chave Pix, Pix copia e cola, comandos).
(() => {
  const $ = (s, el = document) => el.querySelector(s);
  const $$ = (s, el = document) => [...el.querySelectorAll(s)];

  const EN = window.I18N_EN || {};
  const J = {
    pt: { copy: "Copiar", copied: "Copiado", byHand: "Copie à mão", copyCode: "Copiar Pix copia e cola", copyCmds: "Copiar comandos", other: "EN",
          title: "ButureArt — animação 2D quadro a quadro para mesa digitalizadora no Linux",
          desc: "Estúdio 2D gratuito para desenhar e animar personagens de jogo com mesa digitalizadora no Linux: pressão da caneta direto do Wayland, camadas que você escolhe onde aparecem, hitboxes por quadro e exportação para o Godot.",
          ogDesc: "Pressão da caneta de verdade, camadas por contexto, hitboxes por quadro e exportação para o Godot. Grátis e de código aberto para uso não comercial." },
    en: { copy: "Copy", copied: "Copied", byHand: "Copy by hand", copyCode: "Copy Pix copy-and-paste code", copyCmds: "Copy commands", other: "PT",
          title: "ButureArt — frame-by-frame 2D animation for drawing tablets on Linux",
          desc: "Free 2D studio to draw and animate game characters with a drawing tablet on Linux: pen pressure straight from Wayland, layers you choose where to show, per-frame hitboxes and export to Godot.",
          ogDesc: "Real pen pressure, per-context layers, per-frame hitboxes and export to Godot. Free and source-available for noncommercial use." },
  };
  const detect = () => {
    try {
      const saved = localStorage.getItem("lang");
      if (saved === "pt" || saved === "en") return saved;
    } catch { /* sem armazenamento */ }
    const langs = navigator.languages && navigator.languages.length ? navigator.languages : [navigator.language || "pt"];
    return /^pt/i.test(langs[0] || "") ? "pt" : "en";
  };
  let lang = detect();
  const tx = (k) => J[lang][k];

  // copiar para a área de transferência, com o texto do botão voltando depois
  async function copyFrom(btn, text, back) {
    try {
      await navigator.clipboard.writeText(text);
      btn.textContent = tx("copied");
    } catch {
      btn.textContent = tx("byHand");
    }
    setTimeout(() => (btn.textContent = back()), 1600);
  }

  // e-mail montado aqui (robôs simples de spam não leem)
  const email = ["pedrobuture", "gmail.com"].join("@");
  const box = $("#email");
  $("[data-email]", box).textContent = email;
  box.addEventListener("click", (e) => {
    if (e.target.closest("[data-copy]")) return;
    location.href = `mailto:${email}`;
  });
  $("[data-copy]", box).addEventListener("click", (e) => copyFrom(e.currentTarget, email, () => tx("copy")));

  // chave Pix e Pix copia e cola
  $("[data-copy-pix]")?.addEventListener("click", (e) => copyFrom(e.currentTarget, $("#pix b").textContent.trim(), () => tx("copy")));
  const code = "00020101021126580014br.gov.bcb.pix0136853777c5-b781-47fc-97b7-9238093c640f5204000053039865802BR5912PEDRO BUTURE6006BRASIL62070503***630436EC";
  $("[data-copy-pixcode]")?.addEventListener("click", (e) => copyFrom(e.currentTarget, code, () => tx("copyCode")));

  // comandos de instalação (sem os comentários)
  $("[data-copy-cmds]")?.addEventListener("click", (e) => {
    const lines = $("#cmds").textContent.split("\n").filter((l) => l.trim() && !l.trim().startsWith("#"));
    copyFrom(e.currentTarget, lines.join("\n"), () => tx("copyCmds"));
  });

  // trocar o idioma: textos, alt das imagens e título
  const pt = new Map(); // o português original, guardado do próprio HTML
  $$("[data-i18n]").forEach((el) => pt.set(el, el.innerHTML));
  $$("[data-i18n-alt]").forEach((el) => pt.set(el, el.getAttribute("alt")));
  const meta = (sel, v) => $(sel)?.setAttribute("content", v);
  function applyLang() {
    document.documentElement.lang = lang === "pt" ? "pt-BR" : "en";
    $$("[data-i18n]").forEach((el) => {
      const k = el.dataset.i18n;
      el.innerHTML = lang === "en" && EN[k] !== undefined ? EN[k] : pt.get(el);
    });
    $$("[data-i18n-alt]").forEach((el) => {
      const k = el.dataset.i18nAlt;
      el.setAttribute("alt", lang === "en" && EN[k] !== undefined ? EN[k] : pt.get(el));
    });
    document.title = tx("title");
    meta('meta[name="description"]', tx("desc"));
    meta('meta[property="og:title"]', tx("title"));
    meta('meta[property="og:description"]', tx("ogDesc"));
    const btn = $("#lang");
    btn.textContent = tx("other");
    btn.setAttribute("aria-label", lang === "pt" ? "Switch to English" : "Mudar para português");
    $$("[data-copy], [data-copy-pix]").forEach((b) => (b.textContent = tx("copy")));
  }
  $("#lang").addEventListener("click", () => {
    lang = lang === "pt" ? "en" : "pt";
    try {
      localStorage.setItem("lang", lang);
    } catch { /* sem armazenamento */ }
    applyLang();
  });
  if (lang === "en") applyLang();
  else $("#lang").textContent = tx("other");

  $("#year").textContent = String(new Date().getFullYear());
})();
