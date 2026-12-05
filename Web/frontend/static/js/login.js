const loginForm = document.getElementById('loginForm');
const loginError = document.getElementById('loginError');
const submitBtn = loginForm.querySelector('button[type="submit"]');

loginForm.addEventListener('submit', async (event) => {
    event.preventDefault();
    loginError.textContent = '';
    submitBtn.disabled = true;

    try {
        const resposta = await fetch('/api/login', {
            method: 'POST',
            body: new URLSearchParams(new FormData(loginForm))
        });

        if (resposta.ok) {
            const dados = await resposta.json();
            window.location.href = dados.redirect;
            return;
        }

        if (resposta.status === 401) {
            loginError.textContent = 'Usuário ou senha incorretos.';
        } else {
            loginError.textContent = 'Erro no servidor. Tente novamente.';
        }
    } catch (erro) {
        loginError.textContent = 'Não foi possível conectar ao servidor.';
    } finally {
        submitBtn.disabled = false;
    }
});