// Helpers shared by every page.

// Calls our C++ server and returns the JSON reply.
// If the server sends an error, this throws it so the page can show it.
async function api(method, url, body) {
    const options = { method: method, headers: {} };
    if (body !== undefined) {
        options.headers["Content-Type"] = "application/json";
        options.body = JSON.stringify(body);
    }
    const response = await fetch(url, options);
    if (response.status === 204) return null;
    const data = await response.json();
    if (!response.ok) throw new Error(data.error || "Something went wrong");
    return data;
}

// Every page except the login page starts with this.
// It checks who is logged in (or goes to the login page) and draws the menu.
async function startPage(activePage) {
    let user;
    try {
        user = await api("GET", "/api/me");
    } catch (error) {
        location.href = "/index.html";
        return new Promise(function () {}); // stop here; the browser is leaving the page
    }

    const links = [
        ["dashboard.html", "Dashboard"],
        ["resources.html", "Equipment & labs"],
        ["bookings.html", "Bookings"],
        ["maintenance.html", "Maintenance"],
    ];
    if (user.canManage) links.push(["admin.html", "Admin"]);

    const nav = document.getElementById("menu");
    for (const [page, text] of links) {
        const a = make("a", text, page === activePage ? "active" : "");
        a.href = page;
        nav.appendChild(a);
    }

    const box = document.getElementById("user-box");
    box.appendChild(make("span", user.name + " (" + user.title + ")"));
    box.appendChild(makeButton("Log out", async function () {
        await api("POST", "/api/logout");
        location.href = "/index.html";
    }));
    return user;
}

// Creates an element with text. We use textContent (never innerHTML), so
// text typed by users can't turn into HTML or scripts.
function make(tag, text, className) {
    const element = document.createElement(tag);
    if (text !== undefined) element.textContent = text;
    if (className) element.className = className;
    return element;
}

function makeButton(text, onClick, className) {
    const button = make("button", text, className);
    button.type = "button";
    button.addEventListener("click", function () { run(onClick); });
    return button;
}

function badge(status) {
    return make("span", status.replace("_", " "), "badge " + status.toLowerCase());
}

// Fills a <tbody>. makeCells(item) returns the cells of one row
// (each cell is text or an element).
function fillTable(tbodyId, items, makeCells) {
    const tbody = document.getElementById(tbodyId);
    tbody.replaceChildren();
    if (items.length === 0) {
        const td = make("td", "Nothing here yet", "empty");
        td.colSpan = 10;
        tbody.appendChild(make("tr")).appendChild(td);
        return;
    }
    for (const item of items) {
        const tr = make("tr");
        for (const cell of makeCells(item)) {
            const td = make("td");
            if (cell instanceof Node) td.appendChild(cell);
            else td.textContent = cell;
            tr.appendChild(td);
        }
        tbody.appendChild(tr);
    }
}

// Groups several elements into one table cell (e.g. two buttons).
function group(...elements) {
    const span = make("span");
    for (const e of elements) if (e) span.appendChild(e);
    return span;
}

function showMessage(text, isError) {
    const box = document.getElementById("message");
    box.textContent = text;
    box.className = isError ? "message error" : "message ok";
    window.scrollTo(0, 0);
}

// Runs an action and shows any error message on the page.
async function run(action) {
    try {
        await action();
    } catch (error) {
        showMessage(error.message, true);
    }
}

// Calls handler(values) when the form is submitted; values = {fieldName: text}
function onSubmit(formId, handler) {
    const form = document.getElementById(formId);
    form.addEventListener("submit", function (event) {
        event.preventDefault(); // don't reload the page
        run(function () { return handler(Object.fromEntries(new FormData(form)), form); });
    });
}

// "2026-12-11" for tomorrow, used as the default booking date
function tomorrow() {
    const d = new Date();
    d.setDate(d.getDate() + 1);
    return d.getFullYear() + "-" + String(d.getMonth() + 1).padStart(2, "0") + "-" + String(d.getDate()).padStart(2, "0");
}
