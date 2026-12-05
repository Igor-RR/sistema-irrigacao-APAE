# Importações para injeção de variáveis de ambiente
from dotenv import load_dotenv
import os
import secrets


# Importação do servidor fastapi
from fastapi import FastAPI, HTTPException, Request
from fastapi.responses import HTMLResponse
from fastapi import Form
from fastapi.templating import Jinja2Templates
from fastapi.staticfiles import StaticFiles
import uvicorn

# Tipagem de dados dos payload
from pydantic import BaseModel
from datetime import date
from typing import List

# Firebase
import firebase_admin as firebase
from firebase_admin import credentials, db

# Carregamento de variáveis de ambiente
load_dotenv()
firebase_url = os.getenv("FIREBASE_URL")
senha = os.getenv("SENHA")
usuario = os.getenv("USUARIO")

if not firebase._apps:
    # inicializa o sdk python do firebase
    cred = credentials.Certificate("serviceAccountKey.json")
    firebase.initialize_app(cred, {
        'databaseURL': str(firebase_url)
    })


# Diretório onde estão as páginas
templates = Jinja2Templates(directory="../frontend/templates")

app = FastAPI()

# ----- Modelos de dados ----- #

# Estado da bomba
class EstadoBomba(BaseModel):
    estado: bool

class Agendamento(BaseModel):
    dia: int
    mes: int
    ano: int
    horario: str
    duracao: int
    concluido: bool = False

class LimparConcluidos(BaseModel):
    ids: List[str]

# CSS e JS
app.mount("/static", StaticFiles(directory="../frontend/static"), name="static")

# ----- Autenticação & Páginas ----- #

# Login
@app.get("/", response_class=HTMLResponse)
def tela_login(request: Request):
    return templates.TemplateResponse(
        name="login.html",
        request=request,
        context={}
    )

# Dashboard
@app.get("/dashboard", response_class=HTMLResponse)
def painel_principal(request: Request):
    return templates.TemplateResponse(
        name="index.html",
        request=request,
        context={}
    )


def verificar_credenciais(username: str, password: str) -> bool:
    if not usuario or not senha:
        return False  # .env não carregou: nega em vez de dar erro 500

    usuario_ok = secrets.compare_digest(username.encode(), usuario.encode())
    senha_ok = secrets.compare_digest(password.encode(), senha.encode())
    return usuario_ok and senha_ok


@app.post("/api/login")
def login(username: str = Form(...), password: str = Form(...)):
    if verificar_credenciais(username, password):
        return {"status": "sucesso", "redirect": "/dashboard"}

    raise HTTPException(status_code=401, detail="Usuário ou senha incorretos")

# ----- Utilidades ----- #

def validar_data_agendamento(dia: int, mes: int, ano: int):
    """Só aceita datas de hoje até o último dia do próximo mês."""
    hoje = date.today()

    try:
        alvo = date(ano, mes, dia)
    except ValueError:
        raise HTTPException(status_code=400, detail="Data inválida.")

    if alvo < hoje:
        raise HTTPException(status_code=400, detail="Não é possível agendar em uma data que já passou.")

    # Mês seguinte ao atual (com virada de ano)
    if hoje.month == 12:
        limite = (hoje.year + 1, 1)
    else:
        limite = (hoje.year, hoje.month + 1)

    if (alvo.year, alvo.month) > limite:
        raise HTTPException(status_code=400, detail="Só é possível agendar até o próximo mês.")


def chave_ordenacao(item: dict):
    return (item["ano"], item["mes"], item["dia"], str(item["horario"]))

# -----  Endpoints ----- #

# Rota para consultar o estado do botão (Frontend <- RTDB)
@app.get("/api/botaoBomba")
def consultar_estado_botao():
    try:
        conexao = db.reference("/estadoBomba")
        dados = conexao.get()
        return dados if dados else {"estado": None}
    except Exception as e:
        raise HTTPException(status_code=500, detail=str(e))


# Rota para consultar todos os eventos (Frontend <- RTDB)
@app.get("/api/agendamento")
def consultar_agendamentos():
    try:
        conexao = db.reference("/programacoes")
        dados = conexao.get()

        if not dados:
            return {"pendentes": [], "concluidos": []}

        hoje = date.today()
        pendentes = []
        concluidos = []

        for chave, valor in dados.items():
            agendamento = {
                "id": chave,
                "dia": valor.get("dia"),
                # Registros antigos não têm mês/ano: assume o mês atual
                "mes": valor.get("mes", hoje.month),
                "ano": valor.get("ano", hoje.year),
                "horario": valor.get("horario"),
                "duracao": valor.get("duracao"),
                "concluido": valor.get("concluido", False)
            }

            if agendamento["concluido"] is True:
                concluidos.append(agendamento)
            else:
                pendentes.append(agendamento)

        pendentes.sort(key=chave_ordenacao)
        concluidos.sort(key=chave_ordenacao)

        return {"pendentes": pendentes, "concluidos": concluidos}

    except Exception as e:
        raise HTTPException(status_code=500, detail=str(e))


# Rota para o envio do estado do botão da bomba (Frontend -> RTDB)
@app.post("/api/botaoBomba")
def enviar_estado_botao(dado: EstadoBomba):
    try:
        conexao = db.reference("/estadoBomba")
        conexao.set({
            "estado": dado.estado
        })

        print(f"Estado do botão atualizado no FireBase para: {dado.estado}")
        return {"status": "sucesso", "estado": dado.estado}

    except Exception as e:
        raise HTTPException(status_code=500, detail=str(e))


# Rota para o envio da programação da bomba (Frontend -> RTDB)
@app.post("/api/agendamento")
def enviar_agendamento(dado: Agendamento):
    # Validação fora do try para o erro 400 não virar 500
    validar_data_agendamento(dado.dia, dado.mes, dado.ano)

    try:
        conexao = db.reference("/programacoes")
        novo_evento = conexao.push({
            "dia": dado.dia,
            "mes": dado.mes,
            "ano": dado.ano,
            "horario": dado.horario,
            "duracao": dado.duracao,
            "concluido": False
        })

        print(f"Agendamento enviado ao FireBase com ID:{novo_evento.key}")
        return {"status": "sucesso", "id": novo_evento.key}
    except Exception as e:
        raise HTTPException(status_code=500, detail=str(e))


# Rota para limpar as notificações: apaga só os concluídos que o usuário viu
@app.post("/api/agendamento/limpar_concluidos")
def limpar_concluidos(dado: LimparConcluidos):
    try:
        conexao = db.reference("/programacoes")
        dados = conexao.get() or {}

        # Em RTDB, atribuir None a um filho dentro de update() apaga o filho
        remocoes = {
            id_evento: None
            for id_evento in dado.ids
            if id_evento in dados and dados[id_evento].get("concluido") is True
        }

        if remocoes:
            conexao.update(remocoes)

        return {"status": "sucesso", "removidos": len(remocoes)}

    except Exception as e:
        raise HTTPException(status_code=500, detail=str(e))


# ==========================================
#         ROTAS DE TESTE (MOCK ESP32)
# ==========================================

# Simula o ESP32 avisando que terminou uma rega específica
@app.get("/api/teste/concluir/{id_evento}")
def simular_esp32_conclusao(id_evento: str):
    try:
        conexao = db.reference(f"/programacoes/{id_evento}")

        if not conexao.get():
            raise HTTPException(status_code=404, detail="Evento não encontrado no Firebase.")

        conexao.update({"concluido": True})
        return {"status": "sucesso", "mensagem": f"Evento {id_evento} marcado como concluído!"}

    except HTTPException:
        raise
    except Exception as e:
        raise HTTPException(status_code=500, detail=str(e))


# Teste de agendaments
@app.get("/api/teste/gerar_relatorio")
def gerar_dados_teste_relatorio():
    try:
        conexao = db.reference("/programacoes")
        hoje = date.today()

        for i in range(1, 4):
            conexao.push({
                "dia": hoje.day,
                "mes": hoje.month,
                "ano": hoje.year,
                "horario": f"{9 + i:02d}:00",
                "duracao": 20,
                "concluido": True
            })

        return {
            "status": "sucesso",
            "mensagem": "3 eventos concluídos injetados no Firebase!"
        }
    except Exception as e:
        raise HTTPException(status_code=500, detail=str(e))

# Subir servidor
if __name__ == "__main__":
    uvicorn.run("server:app", host="127.0.0.1", port=8000, reload=True)