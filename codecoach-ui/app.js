// ===== Configuración de endpoints =====
const PROBLEM_API_BASE = "http://localhost:8080";
const EVAL_API_BASE = "http://localhost:8090";
const LLM_API_BASE = "http://localhost:8100";

// Contraseña para crear problemas
const ADMIN_PASSWORD = "codecoach2024";

// Estado en memoria
let currentProblemId = null;
let currentProblem = null;
let currentTests = [];

// Helpers UI
function showAlert(message, type = "danger", timeoutMs = 4000) {
  const container = document.getElementById("alertContainer");
  const id = "alert-" + Date.now();

  const div = document.createElement("div");
  div.id = id;
  div.className = `alert alert-${type} alert-dismissible fade show`;
  div.role = "alert";
  div.textContent = message;

  const btn = document.createElement("button");
  btn.type = "button";
  btn.className = "btn-close";
  btn.setAttribute("data-bs-dismiss", "alert");
  btn.setAttribute("aria-label", "Close");
  div.appendChild(btn);

  container.appendChild(div);

  if (timeoutMs > 0) {
    setTimeout(() => {
      const el = document.getElementById(id);
      if (el) el.remove();
    }, timeoutMs);
  }
}

function setLoading(button, isLoading, textIdle = "Ejecutar y analizar") {
  if (!button) return;
  if (isLoading) {
    button.disabled = true;
    button.dataset.originalText = button.textContent;
    button.textContent = "Procesando...";
  } else {
    button.disabled = false;
    button.textContent = button.dataset.originalText || textIdle;
  }
}

// Helper para mostrar texto en <pre>
function escapeHtml(str) {
  if (!str) return "";
  return str
    .replace(/&/g, "&amp;")
    .replace(/</g, "&lt;")
    .replace(/>/g, "&gt;");
}

// ===== Cargar problemas por categoría =====
async function loadProblemsByCategory() {
  const categoryInput = document.getElementById("categoryInput");
  const category = categoryInput.value.trim();
  if (!category) {
    showAlert("Debes escribir una categoría (por ejemplo, demo).", "warning");
    return;
  }

  const list = document.getElementById("problemsList");
  list.innerHTML = `<li class="list-group-item small text-muted">Cargando...</li>`;

  try {
    const url = `${PROBLEM_API_BASE}/problems?category=${encodeURIComponent(
      category
    )}`;
    const res = await fetch(url);
    if (!res.ok) {
      throw new Error(`HTTP ${res.status}`);
    }
    const problems = await res.json();

    list.innerHTML = "";
    if (!Array.isArray(problems) || problems.length === 0) {
      list.innerHTML = `<li class="list-group-item small text-muted">No hay problemas para esta categoría.</li>`;
      return;
    }

    problems.forEach((p) => {
      const li = document.createElement("li");
      li.className =
        "list-group-item list-group-item-action d-flex justify-content-between align-items-center";
      li.style.cursor = "pointer";
      li.textContent = p.title;
      li.onclick = () => selectProblem(p.id, p.title);
      list.appendChild(li);
    });
  } catch (err) {
    console.error(err);
    list.innerHTML = `<li class="list-group-item small text-muted">Error al cargar problemas.</li>`;
    showAlert("Error al cargar problemas. Revisa la consola del navegador.", "danger");
  }
}

// ===== Seleccionar problema (detalle) =====
async function selectProblem(problemId, titleFromList) {
  try {
    const url = `${PROBLEM_API_BASE}/problems/${encodeURIComponent(
      problemId
    )}`;
    const res = await fetch(url);
    if (!res.ok) {
      throw new Error(`HTTP ${res.status}`);
    }
    const p = await res.json();

    currentProblemId = p.id;
    currentProblem = p;
    currentTests = Array.isArray(p.tests) ? p.tests : [];

    // UI
    document.getElementById("problemTitle").textContent =
      p.title || titleFromList || "Problema";
    document.getElementById("problemStatement").textContent =
      p.statement || "";

    const testsDiv = document.getElementById("problemTests");
    if (currentTests.length === 0) {
      testsDiv.innerHTML =
        "<p class='text-muted small'>Este problema no tiene tests registrados.</p>";
    } else {
      let html = "<ul class='list-unstyled'>";
      currentTests.forEach((t, idx) => {
        html += `<li class="mb-1">
          <code>Input #${idx}:</code>
          <pre class="d-inline-block bg-light border rounded px-1 py-0 small">${escapeHtml(
            t.input || ""
          )}</pre><br/>
          <code>Output esperado:</code>
          <pre class="d-inline-block bg-light border rounded px-1 py-0 small">${escapeHtml(
            t.expected_output || ""
          )}</pre>
        </li>`;
      });
      html += "</ul>";
      testsDiv.innerHTML = html;
    }
  } catch (err) {
    console.error(err);
    showAlert("Error al cargar el detalle del problema.", "danger");
  }
}

// ===== Crear problema desde el formulario =====

// Parsea el textarea de tests: "input|output" por línea
function parseTestsFromTextarea(text) {
  const lines = text.split("\n");
  const tests = [];

  for (const rawLine of lines) {
    const line = rawLine.trim();
    if (!line) continue;
    const parts = line.split("|");
    if (parts.length < 2) continue;

    const input = parts[0].trim();
    const expected = parts.slice(1).join("|").trim(); // por si el output contiene '|'

    tests.push({
      input: input,
      expected_output: expected,
      time_limit_ms: 2000,
    });
  }

  return tests;
}

async function createProblemFromForm() {
  const titleEl = document.getElementById("newProblemTitle");
  const categoryEl = document.getElementById("newProblemCategory");
  const statementEl = document.getElementById("newProblemStatement");
  const solutionEl = document.getElementById("newProblemSolution");
  const testsEl = document.getElementById("newProblemTests");

  const title = titleEl.value.trim();
  const category = categoryEl.value.trim();
  const statement = statementEl.value.trim();
  const solution = solutionEl.value;
  const testsText = testsEl.value;

  if (!title || !category || !statement || !solution.trim()) {
    showAlert("Título, categoría, enunciado y solución son obligatorios.", "warning");
    return;
  }

  const tests = parseTestsFromTextarea(testsText);
  if (tests.length === 0) {
    showAlert("Debes definir al menos un test en el formato input|output.", "warning");
    return;
  }

  const body = {
    title: title,
    statement: statement,
    category: category,
    solution_code: solution,
    tests: tests,
  };

  try {
    const res = await fetch(`${PROBLEM_API_BASE}/problems`, {
      method: "POST",
      // usamos text/plain para evitar preflight CORS
      headers: {
        "Content-Type": "text/plain;charset=UTF-8",
      },
      body: JSON.stringify(body),
    });

    const text = await res.text();
    let json = null;
    try {
      json = JSON.parse(text);
    } catch (e) {
      console.warn("Respuesta /problems no es JSON puro:", text);
    }

    if (!res.ok) {
      console.error("Error creando problema:", res.status, text);
      showAlert(
        `Error al crear problema (HTTP ${res.status}). Revisa la consola.`,
        "danger"
      );
      return;
    }

    showAlert("Problema creado y almacenado correctamente.", "success");

    // Si la categoría es la misma que la que tienes seleccionada, recarga la lista
    const catInput = document.getElementById("categoryInput");
    if (catInput.value.trim() === category) {
      loadProblemsByCategory();
    }

    // Opcional: limpiar campos (menos la categoría)
    titleEl.value = "";
    statementEl.value = "";
    solutionEl.value = "";
    testsEl.value = "";
  } catch (err) {
    console.error(err);
    showAlert("Error inesperado al crear el problema. Revisa la consola.", "danger");
  }
}

// ===== Ejecutar y analizar (evaluate + analyze) =====
async function runAndAnalyze() {
  const btnRun = document.getElementById("btnRun");
  if (!currentProblemId || !currentProblem) {
    showAlert("Primero selecciona un problema de la lista.", "warning");
    return;
  }

  const sourceCode = document.getElementById("sourceCode").value;
  const language = document.getElementById("languageSelect").value;

  if (!sourceCode.trim()) {
    showAlert("Escribe tu código antes de ejecutar.", "warning");
    return;
  }

  setLoading(btnRun, true);

  try {
    // 1) Llamar al motor de evaluación
    const evalBody = {
      problem_id: currentProblemId,
      source_code: sourceCode,
    };

    const evalRes = await fetch(`${EVAL_API_BASE}/evaluate`, {
      method: "POST",
      // usamos text/plain para evitar preflight CORS
      headers: {
        "Content-Type": "text/plain;charset=UTF-8",
      },
      body: JSON.stringify(evalBody),
    });

    if (!evalRes.ok) {
      const text = await evalRes.text().catch(() => "");
      console.error("Error /evaluate:", evalRes.status, text);
      showAlert(`Error en /evaluate: ${evalRes.status}`, "danger");
      return;
    }

    const evalJson = await evalRes.json();

    // Mostrar resultados del motor
    renderEvaluation(evalJson);

    // 2) Preparar body para llm-coach
    const llmBody = {
      problem: {
        id: currentProblemId,
        title: currentProblem.title,
        statement: currentProblem.statement,
      },
      submission: {
        language: language,
        source_code: sourceCode,
      },
      evaluation: evalJson,
    };

    const llmRes = await fetch(`${LLM_API_BASE}/analyze`, {
      method: "POST",
      headers: {
        "Content-Type": "text/plain;charset=UTF-8",
      },
      body: JSON.stringify(llmBody),
    });

    if (!llmRes.ok) {
      const text = await llmRes.text().catch(() => "");
      console.error("Error /analyze:", llmRes.status, text);
      showAlert(`Error en /analyze: ${llmRes.status}`, "danger");
      return;
    }

    const llmJson = await llmRes.json();
    renderLLMFeedback(llmJson);

    showAlert("Evaluación y análisis completados.", "success", 2500);
  } catch (err) {
    console.error(err);
    showAlert("Error al ejecutar o analizar la solución. Revisa la consola.", "danger");
  } finally {
    setLoading(btnRun, false);
  }
}

// ===== Renderizar resultados del motor de evaluación =====
function renderEvaluation(evalJson) {
  const summaryDiv = document.getElementById("evalSummary");
  const testsDiv = document.getElementById("evalTests");

  if (!evalJson) {
    summaryDiv.textContent = "Sin resultados.";
    testsDiv.innerHTML = "";
    return;
  }

  const status = evalJson.status || "";
  const compiled = evalJson.compiled ? "sí" : "no";
  const passedAll = evalJson.passed_all ? "sí" : "no";
  const failedIdx = evalJson.failed_test_index ?? -1;

  summaryDiv.innerHTML = `
    <p class="mb-1"><strong>Compiló:</strong> ${compiled}</p>
    <p class="mb-1"><strong>Pasó todos los tests:</strong> ${passedAll}</p>
    <p class="mb-1"><strong>Estado general:</strong> ${status}</p>
    <p class="mb-1"><strong>Índice primer test fallado:</strong> ${failedIdx}</p>
    <p class="mb-1"><strong>Último stdout:</strong>
      <pre class="bg-light border rounded px-2 py-1 small mb-1">${escapeHtml(
        evalJson.last_stdout || ""
      )}</pre>
    </p>
    <p class="mb-0"><strong>Último stderr:</strong>
      <pre class="bg-light border rounded px-2 py-1 small mb-0">${escapeHtml(
        evalJson.last_stderr || ""
      )}</pre>
    </p>
  `;

  const tests = Array.isArray(evalJson.tests) ? evalJson.tests : [];
  if (tests.length === 0) {
    testsDiv.innerHTML =
      "<p class='text-muted small mt-2'>Sin detalles de tests.</p>";
    return;
  }

  let html = `
    <div class="table-responsive">
      <table class="table table-sm table-striped table-bordered align-middle">
        <thead class="table-light">
          <tr>
            <th>#</th>
            <th>OK</th>
            <th>Reason</th>
            <th>Input</th>
            <th>Esperado</th>
            <th>Obtenido</th>
            <th>Exit</th>
            <th>t (ms)</th>
            <th>mem (KB)</th>
          </tr>
        </thead>
        <tbody>
  `;

  tests.forEach((t, idx) => {
    html += `
      <tr class="${t.ok ? "table-success" : "table-danger"}">
        <td>${idx}</td>
        <td>${t.ok ? "✔" : "✘"}</td>
        <td>${t.reason || ""}</td>
        <td><pre class="small mb-0">${escapeHtml(t.input || "")}</pre></td>
        <td><pre class="small mb-0">${escapeHtml(t.expected || "")}</pre></td>
        <td><pre class="small mb-0">${escapeHtml(t.got || "")}</pre></td>
        <td>${t.exit_code ?? ""}</td>
        <td>${t.time_ms ?? ""}</td>
        <td>${t.memory_kb ?? ""}</td>
      </tr>
    `;
  });

  html += `</tbody></table></div>`;
  testsDiv.innerHTML = html;
}

// ===== Renderizar feedback del LLM =====
function renderLLMFeedback(llmJson) {
  if (!llmJson) return;

  document.getElementById("aiComplexity").textContent =
    llmJson.estimated_complexity || "-";

  document.getElementById("aiComplexityExplanation").textContent =
    llmJson.complexity_explanation || "-";

  document.getElementById("aiAlgoType").textContent =
    llmJson.algorithm_type || "-";

  document.getElementById("aiSummary").textContent =
    llmJson.summary || "Sin resumen.";

  const hintsUl = document.getElementById("aiHints");
  const suggUl = document.getElementById("aiSuggestions");
  const warnUl = document.getElementById("aiWarnings");

  hintsUl.innerHTML = "";
  suggUl.innerHTML = "";
  warnUl.innerHTML = "";

  (llmJson.hints || []).forEach((h) => {
    const li = document.createElement("li");
    li.textContent = h;
    hintsUl.appendChild(li);
  });

  (llmJson.suggestions || []).forEach((s) => {
    const li = document.createElement("li");
    li.textContent = s;
    suggUl.appendChild(li);
  });

  (llmJson.warnings || []).forEach((w) => {
    const li = document.createElement("li");
    li.textContent = w;
    warnUl.appendChild(li);
  });
}

// ===== Inicializar eventos =====
window.addEventListener("DOMContentLoaded", () => {
  // Botón para cargar problemas por categoría
  document
    .getElementById("btnLoadProblems")
    .addEventListener("click", loadProblemsByCategory);

  // Botón para ejecutar y analizar
  document.getElementById("btnRun").addEventListener("click", runAndAnalyze);

  // Botón para crear problema (con contraseña)
  const btnCreate = document.getElementById("btnCreateProblem");
  if (btnCreate) {
    btnCreate.addEventListener("click", async () => {
      console.log("Click en crear problema"); // para verificar en consola

      const pwd = window.prompt("Ingrese la contraseña para crear problemas:");

      // Si el usuario cancela el prompt
      if (pwd === null) {
        showAlert("Creación de problema cancelada.", "info", 2500);
        return;
      }

      // Si la contraseña es incorrecta
      if (pwd !== ADMIN_PASSWORD) {
        showAlert("Contraseña incorrecta. No se creó el problema.", "danger");
        return;
      }

      // Si la contraseña es correcta, procedemos
      await createProblemFromForm();
    });
  }

  // categoría por defecto
  document.getElementById("categoryInput").value = "demo";

  // y dejamos también demo en el formulario de creación si está vacío
  const newCat = document.getElementById("newProblemCategory");
  if (newCat && !newCat.value) {
    newCat.value = "demo";
  }
});

