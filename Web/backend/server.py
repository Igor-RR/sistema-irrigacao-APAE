import json
import os
import re
import secrets
import time
from datetime import date, datetime, timedelta, timezone
from pathlib import Path
from typing import List

from dotenv import load_dotenv
from fastapi import APIRouter, Depends, FastAPI, Form, HTTPException, Request
from fastapi.responses import HTMLResponse, JSONResponse, RedirectResponse
from fastapi.staticfiles import StaticFiles
from fastapi.templating import Jinja2Templates
from itsdangerous import BadSignature, URLSafeTimedSerializer
from pydantic import BaseModel, Field

import firebase_admin as firebase
from firebase_admin import credentials, db

# ----- Configuração (variáveis de ambiente) ----- #

# Raiz do projeto (a pasta que contém backend/ e frontend/)
BASE_DIR = Path(__file__).resolve().parent.parent

load_dotenv()  # só tem efeito localmente (na Vercel, as variáveis já existem)

firebase_url = os.getenv("FIREBASE_URL")
senha = os.getenv("SENHA")
usuario = os.getenv("USUARIO")
SECRET_KEY = os.getenv("SECRET_KEY")

EM_PRODUCAO = bool(os.getenv("VERCEL"))              # a Vercel define esta variável
ROTAS_DE_TESTE = os.getenv("ROTAS_DE_TESTE") == "1"  # só para uso local


def iniciar_firebase():
    """Na Vercel as credenciais vêm da variável FIREBASE_CREDENTIALS (JSON completo).
    Localmente, usa o arquivo serviceAccountKey.json."""
    if firebase._apps:
        return

    credenciais_json = os.getenv("FIREBASE_CREDENTIALS")

    if credenciais_json:
        cred = credentials.Certificate(json.loads(credenciais_json))
    else:
        candidatos = [
            BASE_DIR / "backend" / "serviceAccountKey.json",
            BASE_DIR / "serviceAccountKey.json",
        ]
        caminho = next((c for c in candidatos if c.exists()), None)
        if caminho is None:
            raise RuntimeError(
                "Credenciais do Firebase não encontradas: defina FIREBASE_CREDENTIALS "
                "ou coloque o serviceAccountKey.json em backend/."
            )
        cred = credentials.Certificate(str(caminho))

    firebase.initialize_app(cred, {"databaseURL": str(firebase_url)})


iniciar_firebase()

templates = Jinja2Templates(directory=str(BASE_DIR / "frontend" / "templates"))

app = FastAPI()

# ----- Sessão por cookie assinado ----- #
# Em ambiente serverless não dá para guardar sessão na memória do servidor,
# então o login vira um cookie assinado com a SECRET_KEY.

COOKIE_NOME = "sessao_irrigacao"
SESSAO_SEGUNDOS = 12 * 60 * 60  # 12 horas

serializer = URLSafeTimedSerializer(SECRET_KEY, salt="sessao-irrigacao") if SECRET_KEY else None


def usuario_logado(request: Request) -> bool:
    if serializer is None or not usuario:
        return False

    token = request.cookies.get(COOKIE_NOME)
    if not token:
        return False

    try:
        dados = serializer.loads(token, max_age=SESSAO_SEGUNDOS)
    except BadSignature:  # inclui assinatura expirada
        return False

    # Se o usuário configurado mudar, as sessões antigas deixam de valer
    return dados.get("u") == usuario


def exigir_login(request: Request):
    if not usuario_logado(request):
        raise HTTPException(status_code=401, detail="Não autenticado.")


def verificar_credenciais(username: str, password: str) -> bool:
    if not usuario or not senha:
        return False  # variáveis não configuradas: nega em vez de dar erro 500

    usuario_ok = secrets.compare_digest(username.encode(), usuario.encode())
    senha_ok = secrets.compare_digest(password.encode(), senha.encode())
    return usuario_ok and senha_ok


# ----- Utilidades ----- #

def hoje_brasil() -> date:
    """Data de hoje no horário de Brasília (UTC-3, sem horário de verão).
    O servidor da Vercel roda em UTC, então não dá para usar date.today()."""
    return datetime.now(timezone(timedelta(hours=-3))).date()


ID_VALIDO = re.compile(r"[-_A-Za-z0-9]{1,40}")  # ids do Firebase


def validar_id(id_evento: str):
    if not ID_VALIDO.fullmatch(id_evento):
        raise HTTPException(status_code=400, detail="Id de agendamento inválido.")


def erro_interno(e: Exception) -> HTTPException:
    # O detalhe técnico vai só para o log, não para quem acessa o site
    print(f"Erro interno: {e!r}")
    return HTTPException(status_code=500, detail="Erro interno no servidor.")


def validar_data_agendamento(dia: int, mes: int, ano: int):
    """Só aceita datas de hoje até o último dia do próximo mês."""
    hoje = hoje_brasil()

    try:
        alvo = date(ano, mes, dia)
    except ValueError:
        raise HTTPException(status_code=400, detail="Data inválida.")

    if alvo < hoje:
        raise HTTPException(status_code=400, detail="Não é possível agendar em uma data que já passou.")

    if hoje.month == 12:
        limite = (hoje.year + 1, 1)
    else:
        limite = (hoje.year, hoje.month + 1)

    if (alvo.year, alvo.month) > limite:
        raise HTTPException(status_code=400, detail="Só é possível agendar até o próximo mês.")


def chave_ordenacao(item: dict):
    return (item["ano"], item["mes"], item["dia"], str(item["horario"]))


def ler_estado_bomba() -> dict:
    dados = db.reference("/estadoBomba").get()
    return dados if dados else {"estado": None}


def listar_agendamentos():
    """Devolve (pendentes, concluidos)."""
    dados = db.reference("/programacoes").get()
    if not dados:
        return [], []

    hoje = hoje_brasil()
    pendentes = []
    concluidos = []

    for chave, valor in dados.items():
        # Ignora registros incompletos (ex.: resto de um agendamento apagado
        # enquanto o ESP32 ainda gravava "concluido")
        if not isinstance(valor, dict) or valor.get("dia") is None or valor.get("horario") is None:
            continue

        agendamento = {
            "id": chave,
            "dia": valor.get("dia"),
            # Registros antigos não têm mês/ano: assume o mês atual
            "mes": valor.get("mes", hoje.month),
            "ano": valor.get("ano", hoje.year),
            "horario": valor.get("horario"),
            "duracao": valor.get("duracao"),
            "concluido": valor.get("concluido", False),
        }

        if agendamento["concluido"] is True:
            concluidos.append(agendamento)
        else:
            pendentes.append(agendamento)

    pendentes.sort(key=chave_ordenacao)
    concluidos.sort(key=chave_ordenacao)
    return pendentes, concluidos


# ----- Modelos de dados ----- #

class EstadoBomba(BaseModel):
    estado: bool


class Agendamento(BaseModel):
    dia: int = Field(ge=1, le=31)
    mes: int = Field(ge=1, le=12)
    ano: int = Field(ge=2000, le=2100)
    horario: str = Field(pattern=r"^([01]\d|2[0-3]):[0-5]\d$")  # HH:MM
    duracao: int = Field(ge=1)
    concluido: bool = False


class LimparConcluidos(BaseModel):
    ids: List[str]


# ----- Páginas e autenticação ----- #

@app.get("/", response_class=HTMLResponse)
def tela_login(request: Request):
    if usuario_logado(request):
        return RedirectResponse(url="/dashboard", status_code=303)

    return templates.TemplateResponse(name="login.html", request=request, context={})


@app.get("/dashboard", response_class=HTMLResponse)
def painel_principal(request: Request):
    if not usuario_logado(request):
        return RedirectResponse(url="/", status_code=303)

    resposta = templates.TemplateResponse(name="index.html", request=request, context={})
    resposta.headers["Cache-Control"] = "no-store"  # não guardar o painel no cache do navegador
    return resposta


@app.post("/api/login")
def login(username: str = Form(...), password: str = Form(...)):
    if serializer is None:
        raise HTTPException(status_code=500, detail="Servidor sem SECRET_KEY configurada.")

    if not verificar_credenciais(username, password):
        time.sleep(1)  # atrasa tentativas seguidas de adivinhar a senha
        raise HTTPException(status_code=401, detail="Usuário ou senha incorretos")

    resposta = JSONResponse({"status": "sucesso", "redirect": "/dashboard"})
    resposta.set_cookie(
        key=COOKIE_NOME,
        value=serializer.dumps({"u": usuario}),
        max_age=SESSAO_SEGUNDOS,
        httponly=True,          # o JavaScript da página não consegue ler o cookie
        secure=EM_PRODUCAO,     # na Vercel (https), só trafega em conexão segura
        samesite="lax",
        path="/",
    )
    return resposta


@app.post("/api/logout")
def logout():
    resposta = JSONResponse({"status": "sucesso"})
    resposta.delete_cookie(COOKIE_NOME, path="/")
    return resposta


# ----- API (todas exigem login) ----- #

api = APIRouter(prefix="/api", dependencies=[Depends(exigir_login)])


# Estado da bomba + agendamentos numa só requisição (o painel usa esta)
@api.get("/estado")
def consultar_estado():
    try:
        pendentes, concluidos = listar_agendamentos()
        return {"bomba": ler_estado_bomba(), "pendentes": pendentes, "concluidos": concluidos}
    except Exception as e:
        raise erro_interno(e)


@api.get("/botaoBomba")
def consultar_estado_botao():
    try:
        return ler_estado_bomba()
    except Exception as e:
        raise erro_interno(e)


@api.post("/botaoBomba")
def enviar_estado_botao(dado: EstadoBomba):
    try:
        db.reference("/estadoBomba").set({"estado": dado.estado})
        print(f"Estado do botão atualizado no Firebase para: {dado.estado}")
        return {"status": "sucesso", "estado": dado.estado}
    except Exception as e:
        raise erro_interno(e)


@api.get("/agendamento")
def consultar_agendamentos():
    try:
        pendentes, concluidos = listar_agendamentos()
        return {"pendentes": pendentes, "concluidos": concluidos}
    except Exception as e:
        raise erro_interno(e)


@api.post("/agendamento")
def enviar_agendamento(dado: Agendamento):
    # Validação fora do try para o erro 400 não virar 500
    validar_data_agendamento(dado.dia, dado.mes, dado.ano)

    try:
        novo_evento = db.reference("/programacoes").push({
            "dia": dado.dia,
            "mes": dado.mes,
            "ano": dado.ano,
            "horario": dado.horario,
            "duracao": dado.duracao,
            "concluido": False,
        })
        print(f"Agendamento enviado ao Firebase com ID: {novo_evento.key}")
        return {"status": "sucesso", "id": novo_evento.key}
    except Exception as e:
        raise erro_interno(e)


# Apaga as notificações (agendamentos concluídos) que o usuário já viu
@api.post("/agendamento/limpar_concluidos")
def limpar_concluidos(dado: LimparConcluidos):
    for id_evento in dado.ids:
        validar_id(id_evento)

    try:
        conexao = db.reference("/programacoes")
        dados = conexao.get() or {}

        # No Realtime Database, atribuir None a um filho dentro de update() apaga o filho
        remocoes = {
            id_evento: None
            for id_evento in dado.ids
            if id_evento in dados and dados[id_evento].get("concluido") is True
        }

        if remocoes:
            conexao.update(remocoes)

        return {"status": "sucesso", "removidos": len(remocoes)}
    except Exception as e:
        raise erro_interno(e)


# Cancela (apaga) um agendamento que ainda não foi concluído
@api.delete("/agendamento/{id_evento}")
def cancelar_agendamento(id_evento: str):
    validar_id(id_evento)

    try:
        conexao = db.reference(f"/programacoes/{id_evento}")
        evento = conexao.get()

        if not evento:
            raise HTTPException(status_code=404, detail="Agendamento não encontrado.")

        if evento.get("concluido") is True:
            raise HTTPException(
                status_code=409,
                detail="Agendamento já concluído. Use 'Limpar notificações' para removê-lo.",
            )

        conexao.delete()
        print(f"Agendamento {id_evento} cancelado")
        return {"status": "sucesso", "id": id_evento}
    except HTTPException:
        raise
    except Exception as e:
        raise erro_interno(e)


# ----- Rotas de teste (só local: ROTAS_DE_TESTE=1; nunca na Vercel) ----- #

if ROTAS_DE_TESTE:

    @api.get("/teste/concluir/{id_evento}")
    def simular_esp32_conclusao(id_evento: str):
        validar_id(id_evento)
        try:
            conexao = db.reference(f"/programacoes/{id_evento}")
            if not conexao.get():
                raise HTTPException(status_code=404, detail="Evento não encontrado no Firebase.")

            conexao.update({"concluido": True})
            return {"status": "sucesso", "mensagem": f"Evento {id_evento} marcado como concluído!"}
        except HTTPException:
            raise
        except Exception as e:
            raise erro_interno(e)

    @api.get("/teste/gerar_relatorio")
    def gerar_dados_teste_relatorio():
        try:
            conexao = db.reference("/programacoes")
            hoje = hoje_brasil()

            for i in range(1, 4):
                conexao.push({
                    "dia": hoje.day,
                    "mes": hoje.month,
                    "ano": hoje.year,
                    "horario": f"{9 + i:02d}:00",
                    "duracao": 20,
                    "concluido": True,
                })

            return {"status": "sucesso", "mensagem": "3 eventos concluídos injetados."}
        except Exception as e:
            raise erro_interno(e)


app.include_router(api)

# CSS, JS e imagens (na Vercel são servidos pela CDN)
app.mount("/static", StaticFiles(directory=str(BASE_DIR / "frontend" / "static")), name="static")


# Uso local: na pasta raiz do projeto, rode  uvicorn backend.server:app --reload
if __name__ == "__main__":
    import uvicorn
    uvicorn.run("backend.server:app", host="127.0.0.1", port=8000, reload=True)