import {
    enviar_estado_bomba,
    enviar_agendamento,
    coletar_estado,
    fazer_logout,
    limpar_concluidos,
    cancelar_agendamento
} from "./api.js";

// ----- Elementos da Interface (Bomba e Calendário) ----- //
const pumpIndicator = document.getElementById('pumpIndicator');
const pumpStateText = document.getElementById('pumpStateText');
const manualToggleBtn = document.getElementById('manualToggleBtn');
const manualBtnText = document.getElementById('manualBtnText');
const daysGrid = document.getElementById('daysGrid');
const monthYearDisplay = document.getElementById('monthYearDisplay');
const prevMonthBtn = document.getElementById('prevMonth');
const nextMonthBtn = document.getElementById('nextMonth');
const eventsList = document.getElementById('eventsList');
const scheduleModal = document.getElementById('scheduleModal');
const scheduleForm = document.getElementById('scheduleForm');
const scheduleMonthLabel = document.getElementById('scheduleMonthLabel');
const eventDateInput = document.getElementById('eventDate');
const closeModalBtn = document.getElementById('closeModalBtn');

// ----- Elementos da Interface (Notificações) ----- //
const notificationBtn = document.getElementById('notificationBtn');
const notificationBadge = document.getElementById('notificationBadge');
const reportModal = document.getElementById('reportModal');
const closeReportBtn = document.getElementById('closeReportBtn');
const clearReportBtn = document.getElementById('clearReportBtn');
const reportList = document.getElementById('reportList');

const monthNames = ["JANEIRO", "FEVEREIRO", "MARÇO", "ABRIL", "MAIO", "JUNHO", "JULHO", "AGOSTO", "SETEMBRO", "OUTUBRO", "NOVEMBRO", "DEZEMBRO"];

// ----- Estados ----- //
let isPumpOn = false;
let scheduledEvents = [];   // agendamentos pendentes (calendário e lista)
let completedEvents = [];   // agendamentos concluídos (notificações)

const startDate = new Date();
let viewYear = startDate.getFullYear();
let viewMonth = startDate.getMonth();   // 0-11

// Mês/ano do dia clicado no calendário (usados ao salvar o agendamento)
let selectedMonth = viewMonth + 1;      // 1-12
let selectedYear = viewYear;

// ----- Utilidades ----- //
const monthIndex = (year, month) => year * 12 + month;
const pad = (n) => String(n).padStart(2, '0');

function escapeHtml(valor) {
    return String(valor)
        .replace(/&/g, '&amp;')
        .replace(/</g, '&lt;')
        .replace(/>/g, '&gt;')
        .replace(/"/g, '&quot;')
        .replace(/'/g, '&#39;');
}

function describeEvent(ev) {
    return `Dia ${pad(ev.dia)}/${pad(ev.mes)} • Início: ${escapeHtml(ev.horario)} • Duração: ${escapeHtml(ev.duracao)} min`;
}

// ----- Notificações (agendamentos concluídos) ----- //
function updateNotificationUI() {
    notificationBadge.style.display = completedEvents.length > 0 ? 'block' : 'none';
}

function renderReport() {
    reportList.innerHTML = '';

    if (completedEvents.length === 0) {
        reportList.innerHTML = '<p style="font-size: 12px; color: var(--text-muted);">Nenhuma notificação no momento.</p>';
        return;
    }

    completedEvents.forEach(ev => {
        const card = document.createElement('div');
        card.classList.add('event-card');
        card.innerHTML = `
            <div class="event-info">
                <h4>Irrigação Concluída</h4>
                <span>${describeEvent(ev)}</span>
            </div>
            <span class="event-badge" style="color: var(--accent-green); background: var(--accent-green-glow);">OK</span>
        `;
        reportList.appendChild(card);
    });
}

notificationBtn.addEventListener('click', () => {
    renderReport();
    reportModal.classList.add('open');
});

closeReportBtn.addEventListener('click', () => {
    reportModal.classList.remove('open');
});

clearReportBtn.addEventListener('click', async () => {
    const ids = completedEvents.map(ev => ev.id);

    if (ids.length === 0) {
        reportModal.classList.remove('open');
        return;
    }

    clearReportBtn.disabled = true;
    try {
        await limpar_concluidos(ids);
        // Remove só o que foi limpo (algo novo pode ter chegado enquanto o modal estava aberto)
        completedEvents = completedEvents.filter(ev => !ids.includes(ev.id));
        updateNotificationUI();
        renderCalendar();
        reportModal.classList.remove('open');
    } catch (error) {
        alert(`Não foi possível limpar as notificações: ${error.message}`);
    } finally {
        clearReportBtn.disabled = false;
    }
});

// ----- Bomba (controle manual) ----- //
manualToggleBtn.addEventListener('click', async () => {
    const novoEstado = !isPumpOn;
    manualToggleBtn.disabled = true;

    try {
        await enviar_estado_bomba(novoEstado);
        isPumpOn = novoEstado;
        updatePumpUI();
    } catch (error) {
        alert(`Não foi possível alterar a bomba: ${error.message}`);
    } finally {
        manualToggleBtn.disabled = false;
    }
});

function updatePumpUI() {
    if (isPumpOn) {
        pumpIndicator.classList.add('active');
        pumpStateText.textContent = 'LIGADA';
        pumpStateText.style.color = 'var(--accent-green)';
        manualToggleBtn.classList.remove('off');
        manualToggleBtn.classList.add('on');
        manualBtnText.textContent = 'DESLIGAR BOMBA AGORA';
    } else {
        pumpIndicator.classList.remove('active');
        pumpStateText.textContent = 'DESLIGADA';
        pumpStateText.style.color = 'var(--text-main)';
        manualToggleBtn.classList.remove('on');
        manualToggleBtn.classList.add('off');
        manualBtnText.textContent = 'LIGAR BOMBA AGORA';
    }
}

// ----- Calendário ----- //

// Só é possível navegar entre o mês atual e o próximo
function changeMonth(delta) {
    const now = new Date();
    const currentIdx = monthIndex(now.getFullYear(), now.getMonth());
    const targetIdx = monthIndex(viewYear, viewMonth) + delta;

    if (targetIdx < currentIdx || targetIdx > currentIdx + 1) return;

    viewYear = Math.floor(targetIdx / 12);
    viewMonth = targetIdx % 12;
    renderCalendar();
}

prevMonthBtn.addEventListener('click', () => changeMonth(-1));
nextMonthBtn.addEventListener('click', () => changeMonth(1));

function updateNavButtons(currentIdx) {
    const viewIdx = monthIndex(viewYear, viewMonth);

    prevMonthBtn.disabled = viewIdx <= currentIdx;
    nextMonthBtn.disabled = viewIdx >= currentIdx + 1;

    prevMonthBtn.style.opacity = prevMonthBtn.disabled ? '0.35' : '1';
    nextMonthBtn.style.opacity = nextMonthBtn.disabled ? '0.35' : '1';
    prevMonthBtn.style.cursor = prevMonthBtn.disabled ? 'not-allowed' : 'pointer';
    nextMonthBtn.style.cursor = nextMonthBtn.disabled ? 'not-allowed' : 'pointer';
}

function renderCalendar() {
    daysGrid.innerHTML = '';

    const now = new Date();
    const currentIdx = monthIndex(now.getFullYear(), now.getMonth());
    const isCurrentMonth = monthIndex(viewYear, viewMonth) === currentIdx;
    const currentDay = now.getDate();

    if (monthYearDisplay) monthYearDisplay.textContent = `${monthNames[viewMonth]} ${viewYear}`;
    updateNavButtons(currentIdx);

    const firstDayIndex = new Date(viewYear, viewMonth, 1).getDay();
    const totalDays = new Date(viewYear, viewMonth + 1, 0).getDate();

    for (let i = 0; i < firstDayIndex; i++) {
        const emptyCell = document.createElement('div');
        emptyCell.classList.add('day-cell', 'empty-cell');
        emptyCell.style.visibility = 'hidden';
        daysGrid.appendChild(emptyCell);
    }

    for (let day = 1; day <= totalDays; day++) {
        const dayCell = document.createElement('div');
        dayCell.classList.add('day-cell');
        dayCell.textContent = day;

        // Dias passados só existem no mês atual; no próximo mês tudo está disponível
        if (isCurrentMonth && day < currentDay) {
            dayCell.classList.add('past-day');
        } else {
            dayCell.addEventListener('click', () => {
                selectedMonth = viewMonth + 1;
                selectedYear = viewYear;
                eventDateInput.value = day;
                scheduleMonthLabel.textContent = `${monthNames[viewMonth]} DE ${viewYear}`;
                scheduleModal.classList.add('open');
            });
        }

        if (isCurrentMonth && day === currentDay) dayCell.classList.add('active-day');

        const matchesDay = ev => ev.dia === day && ev.mes === viewMonth + 1 && ev.ano === viewYear;
        const hasPending = scheduledEvents.some(matchesDay);
        const hasDone = completedEvents.some(matchesDay);

        // Cor do dia: amarelo = programada (tem prioridade), verde = concluída
        if (hasPending) {
            dayCell.classList.add('day-pending');
        } else if (hasDone) {
            dayCell.classList.add('day-done');
        }

        daysGrid.appendChild(dayCell);
    }
}

function renderEvents() {
    eventsList.innerHTML = '';

    if (scheduledEvents.length === 0) {
        eventsList.innerHTML = '<p style="font-size: 12px; color: var(--text-muted);">Nenhuma irrigação programada.</p>';
        return;
    }

    scheduledEvents.forEach(ev => {
        const card = document.createElement('div');
        card.classList.add('event-card');
        card.innerHTML = `
            <div class="event-info">
                <h4>Irrigação Programada</h4>
                <span>${describeEvent(ev)}</span>
            </div>
            <div class="event-actions">
                <span class="event-badge">Agendado</span>
                <button type="button" class="event-cancel-btn" data-id="${escapeHtml(ev.id)}" title="Cancelar agendamento">
                    <i class="fa-solid fa-trash"></i>
                </button>
            </div>
        `;
        eventsList.appendChild(card);
    });
}

// Cancelar um agendamento (lixeira em cada card)
eventsList.addEventListener('click', async (e) => {
    const btn = e.target.closest('.event-cancel-btn');
    if (!btn) return;

    if (!confirm('Cancelar este agendamento?')) return;

    btn.disabled = true;
    try {
        await cancelar_agendamento(btn.dataset.id);
        await carregarDadosDoBanco();
    } catch (error) {
        alert(`Não foi possível cancelar: ${error.message}`);
        btn.disabled = false;
    }
});

// ----- Modal de agendamento ----- //
closeModalBtn.addEventListener('click', () => {
    scheduleModal.classList.remove('open');
});

scheduleForm.addEventListener('submit', async (e) => {
    e.preventDefault();
    const date = parseInt(eventDateInput.value);
    const init = document.getElementById('eventTime').value;
    const duration = parseInt(document.getElementById('eventDuration').value);

    if (!date || !init || !duration) return alert('Por favor, preencha todos os campos.');

    // Se o dia escolhido é hoje, o horário precisa ser futuro
    const now = new Date();
    const isToday = date === now.getDate()
        && selectedMonth === now.getMonth() + 1
        && selectedYear === now.getFullYear();

    if (isToday) {
        const [hours, minutes] = init.split(':').map(Number);
        if ((hours * 60 + minutes) <= (now.getHours() * 60 + now.getMinutes())) {
            return alert('Não pode agendar para um horário que já passou hoje!');
        }
    }

    try {
        await enviar_agendamento(date, selectedMonth, selectedYear, init, duration);
        await carregarDadosDoBanco();
        scheduleForm.reset();
        scheduleModal.classList.remove('open');
    } catch (error) {
        alert(`Não foi possível salvar o agendamento: ${error.message}`);
    }
});

// ----- Sincronização com o backend ----- //
async function carregarDadosDoBanco() {
    try {
        const dados = await coletar_estado();

        if (dados.bomba && typeof dados.bomba.estado === 'boolean') {
            isPumpOn = dados.bomba.estado;
            updatePumpUI();
        }

        scheduledEvents = dados.pendentes || [];
        completedEvents = dados.concluidos || [];

        updateNotificationUI();
        renderCalendar();
        renderEvents();
    } catch (error) {
        console.error("Erro ao sincronizar com o backend:", error);
    }
}

// ----- Inicialização ----- //
window.addEventListener('DOMContentLoaded', () => {
    renderCalendar();
    carregarDadosDoBanco();

    // Atualiza a cada 30s para que novas conclusões do ESP32 apareçam no sininho.
    // Com a aba escondida não consulta (economiza as cotas da Vercel e do Firebase).
    setInterval(() => {
        if (document.visibilityState === 'visible') carregarDadosDoBanco();
    }, 30000);

    // Ao voltar para a aba, atualiza na hora
    document.addEventListener('visibilitychange', () => {
        if (document.visibilityState === 'visible') carregarDadosDoBanco();
    });

    // Botão "Sair" da barra lateral
    document.getElementById('logoutBtn').addEventListener('click', async (e) => {
        e.preventDefault();
        await fazer_logout();
        window.location.href = '/';
    });
});