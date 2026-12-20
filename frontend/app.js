// All data comes from the C++ server (/api/...). This file only displays it.
const $ = (selector, root = document) => root.querySelector(selector);
const content = $("#content");
const titles = {
  dashboard: "Dashboard",
  catalogue: "Book catalogue",
  bst: "Binary Search Tree",
  avl: "AVL Tree",
  compare: "BST vs AVL comparison",
};
let showId = 0; // newest navigation wins; older slow responses are dropped
const state = { view: "dashboard", highlight: null, lastOp: null, probe: "" };

const esc = (s) =>
  String(s).replace(
    /[&<>"']/g,
    (c) =>
      ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" })[
        c
      ],
  );

// ---------- server calls ----------
async function call(path, method = "GET", body) {
  let res;
  try {
    res = await fetch("/api" + path, {
      method,
      headers: { "Content-Type": "application/json" },
      body: body ? JSON.stringify(body) : undefined,
    });
  } catch (e) {
    setStatus(false);
    throw new Error(
      "Cannot reach the C++ server. Start it and reload the page.",
    );
  }
  let data;
  try {
    data = await res.json();
  } catch (e) {
    throw new Error("The server sent an unreadable response.");
  }
  setStatus(true);
  return data;
}
function ok(data) {
  if (data.ok === false) throw new Error(data.error);
  return data;
}

function setStatus(up) {
  const el = $("#server-status");
  el.textContent = up ? "C++ server connected" : "C++ server not reachable";
  el.classList.toggle("bad", !up);
}

let toastTimer;
function toast(message, error = false) {
  const el = $("#toast");
  el.textContent = message;
  el.className = "show" + (error ? " error" : "");
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => {
    el.className = "";
  }, 4500);
}

// ---------- navigation ----------
async function show(view) {
  state.view = view;
  history.replaceState(null, "", "#" + view);
  $("#page-title").textContent = titles[view];
  document
    .querySelectorAll("#nav button")
    .forEach((b) => b.classList.toggle("active", b.dataset.view === view));
  // Keep the current screen while loading; only show the spinner if the server is genuinely slow.
  const mine = ++showId;
  const spinTimer = setTimeout(() => {
    if (mine === showId)
      content.innerHTML =
        '<div class="state"><div class="spinner"></div>Loading from the C++ server...</div>';
  }, 250);
  try {
    await views[view](() => mine === showId);
  } catch (e) {
    if (mine !== showId) return;
    content.innerHTML = `<div class="state error"><p>${esc(e.message)}</p><button class="btn" id="retry">Try again</button></div>`;
    $("#retry").onclick = () => show(view);
  } finally {
    clearTimeout(spinTimer);
  }
}
const refresh = () => show(state.view);

// ---------- views ----------
const views = {
  async dashboard(current) {
    const [stats, log] = await Promise.all([
      call("/stats").then(ok),
      call("/log").then(ok),
    ]);
    if (!current()) return;
    const gap = stats.bstHeight - stats.avlHeight;
    content.innerHTML = `
      <div class="grid four">
        <div class="stat"><div class="label">Total books</div><div class="value">${stats.total}</div></div>
        <div class="stat bst"><div class="label">BST height</div><div class="value">${stats.bstHeight}</div></div>
        <div class="stat avl"><div class="label">AVL height</div><div class="value">${stats.avlHeight}</div></div>
        <div class="stat"><div class="label">Smallest possible height</div><div class="value">${stats.idealHeight}</div></div>
      </div>
      <p class="hint" style="margin-top:14px">${
        stats.total === 0
          ? "The catalogue is empty. Add a book or load the sample data to see both trees."
          : gap > 0
            ? `The BST is ${gap} level${gap > 1 ? "s" : ""} taller than the AVL tree for the same ${stats.total} books.`
            : "Both trees currently have the same height."
      }${stats.inSync ? "" : " Warning: the trees are out of sync."}</p>
      <div class="grid two">
        <section class="panel">
          <h2>Quick actions</h2>
          <div class="row">
            <button class="btn primary" id="qa-add">Add book</button>
            <button class="btn" id="qa-sample">Load sorted sample (1001 to 1007)</button>
            <button class="btn danger" id="qa-clear">Clear catalogue</button>
          </div>
          <p class="hint" style="margin-top:12px">The sample inserts seven ISBNs in increasing order, the worst case for a plain BST.</p>
        </section>
        <section class="panel">
          <h2>Recent operations</h2>
          ${log.entries.length ? `<ul class="log">${log.entries.map((e) => `<li>${esc(e)}</li>`).join("")}</ul>` : '<div class="empty">Nothing has happened yet.</div>'}
        </section>
      </div>`;
    $("#qa-add").onclick = openAdd;
    $("#qa-sample").onclick = () =>
      action(() => call("/sample", "POST"), "Sample data loaded.");
    $("#qa-clear").onclick = () => {
      if (confirm("Remove every book from both trees?"))
        action(() => call("/clear", "POST"), "Catalogue cleared.");
    };
  },

  async catalogue(current) {
    const data = ok(await call("/books"));
    if (!current()) return;
    content.innerHTML = `
      <section class="panel">
        <div class="row spread">
          <form class="row" id="search-form">
            <input id="search-isbn" inputmode="numeric" placeholder="Search by ISBN" aria-label="ISBN to search" required>
            <button class="btn primary" type="submit">Search</button>
          </form>
          <span class="hint" style="margin:0">${data.count} book${data.count === 1 ? "" : "s"}, sorted by ISBN (inorder traversal)</span>
        </div>
      </section>
      <div id="search-result"></div>
      <section class="panel">
        ${
          data.count === 0
            ? '<div class="empty">No books yet. Use "Add book" to insert the first one.</div>'
            : `
        <div class="table-wrap"><table>
          <thead><tr><th>ISBN</th><th>Title</th><th>Author</th><th></th></tr></thead>
          <tbody>${data.books
            .map(
              (b) => `
            <tr><td class="isbn">${esc(b.isbn)}</td><td>${esc(b.title)}</td><td>${esc(b.author)}</td>
            <td class="actions"><button class="btn small" data-detail="${b.isbn}">Details</button>
            <button class="btn small danger" data-delete="${b.isbn}">Delete</button></td></tr>`,
            )
            .join("")}
          </tbody></table></div>`
        }
      </section>`;
    $("#search-form").onsubmit = async (e) => {
      e.preventDefault();
      const isbn = $("#search-isbn").value.trim();
      const box = $("#search-result");
      try {
        const r = await call("/books/" + encodeURIComponent(isbn));
        ok(r);
        box.innerHTML = r.found
          ? `<section class="panel result"><strong>${esc(r.book.title)}</strong> by ${esc(r.book.author)} (ISBN ${esc(r.book.isbn)})<br>
             <span class="pill bst">BST: ${r.bst.steps} comparisons</span> <span class="pill avl">AVL: ${r.avl.steps} comparisons</span></section>`
          : `<section class="panel result miss">No book with ISBN ${esc(r.isbn)} in the catalogue.<br>
             <span class="pill bst">BST: ${r.bst.steps} comparisons</span> <span class="pill avl">AVL: ${r.avl.steps} comparisons</span></section>`;
      } catch (err) {
        box.innerHTML = `<section class="panel result miss">${esc(err.message)}</section>`;
      }
    };
    content
      .querySelectorAll("[data-detail]")
      .forEach((b) => (b.onclick = () => openDetail(b.dataset.detail)));
    content
      .querySelectorAll("[data-delete]")
      .forEach((b) => (b.onclick = () => removeBook(b.dataset.delete)));
  },

  bst: (current) => treeView("bst", current),
  avl: (current) => treeView("avl", current),

  async compare(current) {
    const c = ok(
      await call(
        "/compare" +
          (state.probe ? "?isbn=" + encodeURIComponent(state.probe) : ""),
      ),
    );
    if (!current()) return;
    const maxH = Math.max(c.bst.height, c.avl.height, 1);
    const maxS = Math.max(c.bst.avgSteps, c.avl.avgSteps, 1);
    const bar = (cls, label, value, max) =>
      `<div class="bar-row"><span>${label}</span><div class="bar ${cls}" style="width:${(value / max) * 100}%"></div><span>${value}</span></div>`;
    content.innerHTML = `
      <section class="panel"><strong>${esc(c.summary)}</strong>
        <span class="hint" style="display:block;margin:4px 0 0">${c.total} books in both trees. Smallest possible height: ${c.idealHeight}.</span></section>
      <div class="grid two">
        <section class="panel"><h2>Tree height</h2><div class="bars">${bar("bst", "BST", c.bst.height, maxH)}${bar("avl", "AVL", c.avl.height, maxH)}</div></section>
        <section class="panel"><h2>Average comparisons per search</h2>
          <div class="bars">${bar("bst", "BST", c.bst.avgSteps, maxS)}${bar("avl", "AVL", c.avl.avgSteps, maxS)}</div>
          <p class="hint" style="margin-top:10px">Measured by searching every book once in each tree.</p></section>
      </div>
      <section class="panel"><h2>Structure</h2>
        <div class="table-wrap"><table>
          <thead><tr><th></th><th class="num">BST</th><th class="num">AVL</th></tr></thead>
          <tbody>
            <tr><td>Height</td><td class="num">${c.bst.height}</td><td class="num">${c.avl.height}</td></tr>
            <tr><td>Root ISBN</td><td class="num">${c.total ? esc(c.bst.rootIsbn) : "-"}</td><td class="num">${c.total ? esc(c.avl.rootIsbn) : "-"}</td></tr>
            <tr><td>Largest balance factor (absolute)</td><td class="num">${c.bst.worstBalance}</td><td class="num">${c.avl.worstBalance}</td></tr>
            <tr><td>Average comparisons per search</td><td class="num">${c.bst.avgSteps}</td><td class="num">${c.avl.avgSteps}</td></tr>
            <tr><td>Most comparisons for one search</td><td class="num">${c.bst.maxSteps}</td><td class="num">${c.avl.maxSteps}</td></tr>
          </tbody></table></div>
        <p class="hint" style="margin-top:10px">An AVL tree never has a balance factor above 1. A BST has no such limit.</p>
      </section>
      <section class="panel"><h2>Compare one search</h2>
        <form class="row" id="probe-form">
          <input id="probe-isbn" inputmode="numeric" placeholder="ISBN" value="${esc(state.probe)}" required>
          <button class="btn primary" type="submit">Compare search</button>
        </form>
        ${
          c.probe
            ? `<p style="margin-bottom:0">ISBN ${esc(c.probe.isbn)}:
          <span class="pill bst">BST ${c.probe.bstFound ? "found" : "not found"} in ${c.probe.bstSteps} comparisons</span>
          <span class="pill avl">AVL ${c.probe.avlFound ? "found" : "not found"} in ${c.probe.avlSteps} comparisons</span></p>`
            : ""
        }
      </section>`;
    $("#probe-form").onsubmit = (e) => {
      e.preventDefault();
      state.probe = $("#probe-isbn").value.trim();
      refresh();
    };
  },
};

// ---------- tree drawing ----------
async function treeView(kind, current) {
  const isAvl = kind === "avl";
  const [tree, stats] = await Promise.all([
    call("/tree/" + kind).then(ok),
    call("/stats").then(ok),
  ]);
  if (!current()) return;
  const last = state.lastOp;
  content.innerHTML = `
    <div class="grid four" style="margin-bottom:16px">
      <div class="stat ${kind}"><div class="label">Height</div><div class="value">${tree.height}</div></div>
      <div class="stat ${kind}"><div class="label">Nodes</div><div class="value">${tree.nodes}</div></div>
      ${
        isAvl
          ? `<div class="stat avl"><div class="label">Root balance factor</div><div class="value">${stats.avlRootBalance}</div></div>
           <div class="stat avl"><div class="label">Largest balance factor</div><div class="value">${stats.avlWorstBalance}</div></div>`
          : `<div class="stat bst"><div class="label">Largest height difference</div><div class="value">${stats.bstWorstBalance}</div></div>`
      }
    </div>
    <section class="panel">
      <div class="row spread">
        <form class="row" id="del-form"><input id="del-isbn" inputmode="numeric" placeholder="ISBN to delete" required aria-label="ISBN to delete"><button class="btn danger" type="submit">Delete</button></form>
        <span class="hint" style="margin:0">${last ? esc(last.text) : "Add or delete a book to see how this tree reacts."}</span>
      </div>
      ${isAvl && last && last.rotations ? `<p style="margin:12px 0 0"><span class="pill avl">Rotations: ${esc(last.rotations)}</span></p>` : ""}
      ${!isAvl && last && last.bstCase ? `<p style="margin:12px 0 0"><span class="pill bst">Deletion case: ${esc(last.bstCase)}</span></p>` : ""}
    </section>
    <div class="tree-box" id="tree-box">${tree.root ? drawTree(tree.root, kind) : '<div class="state">The tree is empty.</div>'}</div>
    <p class="hint" style="margin-top:10px">${isAvl ? "The number on each node is its balance factor (left height minus right height). The last inserted node is shaded." : "The last inserted node is shaded. Load sorted data to watch this tree turn into a chain."}</p>`;
  $("#del-form").onsubmit = (e) => {
    e.preventDefault();
    removeBook($("#del-isbn").value.trim());
  };
}

function drawTree(root, kind) {
  const nodes = [];
  let index = 0,
    maxDepth = 0;
  (function walk(n, depth) {
    if (!n) return;
    walk(n.left, depth + 1);
    n.col = index++;
    n.depth = depth;
    maxDepth = Math.max(maxDepth, depth);
    nodes.push(n);
    walk(n.right, depth + 1);
  })(root, 0);

  const longest = nodes.reduce((m, n) => Math.max(m, n.isbn.length), 1);
  const w = longest * 7.5 + 18,
    h = 30,
    gapX = w + 12,
    gapY = 84,
    pad = 34;
  const x = (n) => pad + n.col * gapX + w / 2;
  const y = (n) => pad + 12 + n.depth * gapY;
  const width = pad * 2 + nodes.length * gapX,
    height = pad * 2 + 12 + maxDepth * gapY + h;

  let lines = "",
    boxes = "";
  for (const n of nodes) {
    for (const child of [n.left, n.right])
      if (child)
        lines += `<line class="edge" x1="${x(n)}" y1="${y(n)}" x2="${x(child)}" y2="${y(child)}"/>`;
  }
  for (const n of nodes) {
    const hl = n.isbn === state.highlight ? " hl" : "";
    let badge = "";
    if (kind === "avl") {
      const colour = n.balance === 0 ? "#138a72" : "#b7791f";
      badge = `<g class="badge"><circle cx="${x(n) + w / 2 - 2}" cy="${y(n) - h / 2 - 4}" r="10" fill="${colour}"/><text x="${x(n) + w / 2 - 2}" y="${y(n) - h / 2 - 4}">${n.balance}</text></g>`;
    }
    boxes += `<g class="tnode ${kind}${hl}"><title>${esc(n.title)}</title><rect x="${x(n) - w / 2}" y="${y(n) - h / 2}" width="${w}" height="${h}" rx="7"/><text x="${x(n)}" y="${y(n)}">${esc(n.isbn)}</text>${badge}</g>`;
  }
  return `<svg width="${width}" height="${height}" viewBox="0 0 ${width} ${height}" role="img" aria-label="${kind.toUpperCase()} structure">${lines}${boxes}</svg>`;
}

// ---------- actions ----------
async function action(fn, message) {
  try {
    ok(await fn());
    toast(message);
    await refresh();
  } catch (e) {
    toast(e.message, true);
  }
}

async function removeBook(isbn) {
  if (!/^\d+$/.test(isbn)) {
    toast("Enter the ISBN as digits only.", true);
    return;
  }
  if (!confirm(`Delete the book with ISBN ${isbn} from both trees?`)) return;
  try {
    const r = ok(await call("/books/" + isbn, "DELETE"));
    state.highlight = null;
    state.lastOp = {
      text: `Deleted ${r.book.isbn}.`,
      rotations: r.avlRotations,
      bstCase: r.bstCase,
    };
    toast(
      `Deleted ${r.book.title}. BST case: ${r.bstCase}. AVL rotations: ${r.avlRotations || "none"}.`,
    );
    await refresh();
  } catch (e) {
    toast(e.message, true);
  }
}

async function openDetail(isbn) {
  try {
    const r = ok(await call("/books/" + isbn));
    $("#detail-body").innerHTML = `<h2>${esc(r.book.title)}</h2>
      <dl><dt>ISBN</dt><dd>${esc(r.book.isbn)}</dd><dt>Author</dt><dd>${esc(r.book.author)}</dd>
      <dt>Search cost</dt><dd><span class="pill bst">BST ${r.bst.steps} comparisons</span> <span class="pill avl">AVL ${r.avl.steps} comparisons</span></dd></dl>`;
    $("#detail-dialog").showModal();
  } catch (e) {
    toast(e.message, true);
  }
}

function openAdd() {
  $("#add-form").reset();
  $("#add-error").textContent = "";
  $("#add-dialog").showModal();
}

$("#add-form").onsubmit = async (e) => {
  e.preventDefault();
  const form = e.target;
  const submit = form.querySelector("[type=submit]");
  submit.disabled = true;
  try {
    const r = ok(
      await call("/books", "POST", {
        isbn: form.isbn.value.trim(),
        title: form.title.value,
        author: form.author.value,
      }),
    );
    $("#add-dialog").close();
    state.highlight = r.book.isbn;
    state.lastOp = { text: `Added ${r.book.isbn}.`, rotations: r.avlRotations };
    toast(`Added ${r.book.title}. AVL rotations: ${r.avlRotations || "none"}.`);
    await refresh();
  } catch (err) {
    $("#add-error").textContent = err.message;
  } finally {
    submit.disabled = false;
  }
};

$("#add-cancel").onclick = () => $("#add-dialog").close();
$("#detail-close").onclick = () => $("#detail-dialog").close();
$("#open-add").onclick = openAdd;
$("#nav").onclick = (e) => {
  if (e.target.dataset.view) show(e.target.dataset.view);
};

const start = location.hash.slice(1);
show(views[start] ? start : "dashboard");
