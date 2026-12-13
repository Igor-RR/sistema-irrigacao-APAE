// ------ Este arquivo contém as funções para requisições do frontend ------/

// Valida a resposta e devolve o JSON. Em caso de erro, lança uma Error com a mensagem do servidor.
async function tratarResposta(resposta) {
    // Sessão expirada ou ausente: volta para a tela de login
    if (resposta.status === 401) {
        window.location.href = '/';
        throw new Error('Sessão expirada. Faça login novamente.');
    }

    if (!resposta.ok) {
        let detalhe = '';
        try {
            const erro = await resposta.json();
            detalhe = typeof erro.detail === 'string' ? erro.detail : '';
        } catch (_) { /* resposta sem JSON */ }
        throw new Error(detalhe || `Erro HTTP! Status: ${resposta.status}`);
    }
    return resposta.json();
}

export async function enviar_estado_bomba(estado) {
    const resposta = await fetch("/api/botaoBomba", {
        method: "POST",
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ estado })
    });
    return tratarResposta(resposta);
}

export async function enviar_agendamento(dia, mes, ano, horario, duracao) {
    const pacote_de_dados = {
        dia: parseInt(dia),
        mes: parseInt(mes),
        ano: parseInt(ano),
        horario: String(horario),
        duracao: parseInt(duracao)
    };
    const resposta = await fetch("/api/agendamento", {
        method: "POST",
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify(pacote_de_dados)
    });
    return tratarResposta(resposta);
}

export async function coletar_agendamento() {
    const resposta = await fetch("/api/agendamento");
    return tratarResposta(resposta);
}

export async function coletar_estado_bomba() {
    const resposta = await fetch("/api/botaoBomba");
    return tratarResposta(resposta);
}

// Remove do banco as notificações (agendamentos concluídos) que o usuário acabou de ver
export async function limpar_concluidos(ids) {
    const resposta = await fetch("/api/agendamento/limpar_concluidos", {
        method: "POST",
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ ids })
    });
    return tratarResposta(resposta);
}

// Cancela (apaga) um agendamento ainda pendente
export async function cancelar_agendamento(id) {
    const resposta = await fetch(`/api/agendamento/${encodeURIComponent(id)}`, {
        method: "DELETE"
    });
    return tratarResposta(resposta);
}

// Estado da bomba + agendamentos numa só requisição (economiza o plano da Vercel)
export async function coletar_estado() {
    const resposta = await fetch("/api/estado");
    return tratarResposta(resposta);
}

export async function fazer_logout() {
    await fetch("/api/logout", { method: "POST" });
}