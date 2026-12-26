import { data } from "./catalog.js";
const $ = (id) => document.getElementById(id);
const shotButtons = document.querySelectorAll("[data-shot]");
const caption = {
  catalog: "Slate app catalog with Firefox, Telegram and Discord selected",
  selection: "Reviewing the selected apps and estimated disk space",
  runtimes: "Runtime groups for DirectX, Visual C++ and .NET",
  "on-pc": "Installed software and app locations on an example PC",
};

for (const button of shotButtons)
  button.onclick = () => {
    const key = button.dataset.shot;
    $("shot").alt = caption[key];
    $("shot").src = "images/" + key + ".png";
    for (const b of shotButtons) b.setAttribute("aria-pressed", String(b === button));
  };
$("zoomButton").onclick = () => {
  $("largeShot").src = $("shot").src;
  $("largeShot").alt = $("shot").alt;
  $("viewer").showModal();
};
$("closeViewer").onclick = () => $("viewer").close();
$("viewer").onclick = (e) => {
  if (e.target === $("viewer")) $("viewer").close();
};
const chosen = new Set();
const sourceName = (id) =>
  id.startsWith("store:")
    ? "Microsoft Store"
    : id.startsWith("web:")
      ? "Website"
      : /^(gh|url):/.test(id)
        ? "File"
        : "WinGet";
const sizeLabel = (n) => (n >= 1024 ? (n / 1024).toFixed(1) + " GiB" : n + " MiB");
const findText = data.map((a) =>
  [a.name, a.id, a.category, a.info, sourceName(a.id)].join(" ").toLowerCase(),
);
const popular = data.map((a, i) => i).sort((a, b) => data[b].top - data[a].top);
const categories = new Set(data.map((a) => a.category));
for (const cat of categories) $("category").add(new Option(cat, cat));
let onlyChosen = false,
  limit = 12;
function summary() {
  const count = chosen.size;
  $("tray").hidden = !count;
  $("count").textContent = count;
  $("status").textContent = count + " selected";
  let size = 0,
    manual = 0,
    unknown = 0;
  for (const i of chosen) {
    if (data[i].id.startsWith("web:")) manual++;
    else if (data[i].mb) size += data[i].mb;
    else unknown++;
  }
  const parts = [];
  if (size) parts.push("≈ " + sizeLabel(size));
  if (unknown) parts.push(unknown === count ? "Size unknown" : unknown + " with unknown size");
  if (manual) parts.push(manual + (manual === 1 ? " web link" : " web links"));
  $("space").textContent = parts.join(" + ");
}
function render(reset = true) {
  if (reset) limit = 12;
  const words = $("query").value.toLowerCase().trim().split(/\s+/);
  const category = $("category").value;
  const rows = popular.filter((i) =>
    onlyChosen
      ? chosen.has(i)
      : (!category || category === data[i].category) && words.every((t) => findText[i].includes(t)),
  );
  $("selected").setAttribute("aria-pressed", String(onlyChosen));
  $("moreApps").hidden = limit >= rows.length;
  $("empty").hidden = !!rows.length;
  $("noRows").textContent = onlyChosen
    ? "No apps selected yet."
    : "No matching apps. Try a name or a package ID.";
  $("shown").textContent = rows.length
    ? "Showing " + Math.min(limit, rows.length) + " of " + rows.length
    : "";
  const grid = document.createDocumentFragment();
  for (const i of rows.slice(0, limit)) {
    const app = data[i];
    const card = document.createElement("label");
    card.className = "card";
    card.title = app.info + (app.mb ? " · Approx. " + sizeLabel(app.mb) : "");
    card.innerHTML =
      '<img alt="" width="32" height="32"><span><b></b><small></small></span><input type="checkbox"><svg aria-hidden="true"><use href="#tick"/></svg>';
    const icon = card.querySelector("img");
    icon.loading = "lazy";
    icon.decoding = "async";
    icon.src = "icons/" + encodeURIComponent(app.icon);
    card.querySelector("b").textContent = app.name;
    card.querySelector("small").textContent = app.category + " · " + sourceName(app.id);
    const check = card.querySelector("input");
    check.checked = chosen.has(i);
    check.setAttribute("aria-label", app.name);
    check.onchange = () => {
      if (check.checked) chosen.add(i);
      else chosen.delete(i);
      if (onlyChosen) {
        const oldIndex = [...$("grid").children].indexOf(card);
        render(false);
        const inputs = $("grid").querySelectorAll("input");
        (inputs[Math.min(oldIndex, inputs.length - 1)] || $("reset")).focus({ preventScroll: true });
      } else summary();
    };
    grid.append(card);
  }
  $("grid").replaceChildren(grid);
  summary();
}
function showAll() {
  onlyChosen = false;
  $("category").value = "";
  $("query").value = "";
  render();
}
$("reset").onclick = () => {
  showAll();
  $("query").focus();
};
$("query").oninput = $("category").onchange = () => {
  onlyChosen = false;
  render();
};
$("selected").onclick = () => {
  onlyChosen = !onlyChosen;
  $("query").value = "";
  $("category").value = "";
  render();
};
$("moreApps").onclick = () => {
  const old = limit;
  limit += 24;
  render(false);
  $("grid").children[old]?.querySelector("input").focus({ preventScroll: true });
};
$("clear").onclick = () => {
  chosen.clear();
  onlyChosen = false;
  render();
  $("selected").focus({ preventScroll: true });
};
function slateText() {
  const lines = data.filter((a, i) => chosen.has(i)).map((a) => a.id);
  return ["# Slate 1", ...lines, ""].join("\r\n");
}
$("save").onclick = () => {
  if (!chosen.size) return;
  const file = new Blob([slateText()], { type: "text/plain;charset=utf-8" });
  const a = document.createElement("a");
  a.href = URL.createObjectURL(file);
  a.download = "Slate.txt";
  document.body.appendChild(a);
  a.click();
  a.remove();
  setTimeout(() => URL.revokeObjectURL(a.href), 15000);
};
const files = data.filter((app) => sourceName(app.id) === "File").length;
const websites = data.filter((app) => sourceName(app.id) === "Website").length;
$("fileTotal").textContent = files;
$("webTotal").textContent = websites;
$("packageTotal").textContent = data.length - files - websites;
$("totals").replaceChildren(
  data.length + " entries ",
  Object.assign(document.createElement("i"), { textContent: "·" }),
  " " + categories.size + " categories",
);
render();
$("fallback").hidden = true;
$("widgets").hidden = false;
