import { useEffect, useRef, useState } from 'react'
import type { FormEvent } from 'react'
import './AuthPanel.css'
import AdminPanel from './AdminPanel'

interface User {
    id: string
    name: string
    email: string
    role: 'customer' | 'admin'
}

const errors: Record<string, string> = {
    'Email already registered': 'Пользователь с такой почтой уже существует.',
    'Invalid email or password': 'Неверная почта или пароль.',
    'Invalid name, email or password': 'Проверьте правильность введённых данных.',
    'Too many attempts': 'Слишком много попыток. Попробуйте через минуту.',
    'Cannot register user': 'Не удалось создать аккаунт.',
    'Cannot log in': 'Не удалось войти в аккаунт.'
}

export default function AuthPanel({
    onProductsChanged
}: {
    onProductsChanged: () => void
}) {
    const [user, setUser] = useState<User | null>(null)
    const [checking, setChecking] = useState(true)
    const [mode, setMode] = useState<'login' | 'register'>('login')
    const [name, setName] = useState('')
    const [email, setEmail] = useState('')
    const [password, setPassword] = useState('')
    const [error, setError] = useState('')
    const [headerError, setHeaderError] = useState('')
    const [busy, setBusy] = useState(false)

    const dialog = useRef<HTMLDialogElement>(null)

    useEffect(() => {
        const controller = new AbortController()

        fetch('/api/auth/me', {
            credentials: 'same-origin',
            signal: controller.signal
        })
            .then(async response => {
                if (response.status === 401) {
                    return
                }

                if (!response.ok) {
                    throw new Error()
                }

                const data = await response.json()

                setUser(data.user)
            })
            .catch(() => {
                if (!controller.signal.aborted) {
                    setHeaderError('Сервер авторизации недоступен.')
                }
            })
            .finally(() => {
                if (!controller.signal.aborted) {
                    setChecking(false)
                }
            })

        return () => controller.abort()
    }, [])

    function openDialog() {
        setMode('login')
        setName('')
        setEmail('')
        setPassword('')
        setError('')
        setHeaderError('')

        dialog.current?.showModal()
    }

    function changeMode(value: 'login' | 'register') {
        setMode(value)
        setError('')
        setPassword('')
    }

    async function submit(event: FormEvent<HTMLFormElement>) {
        event.preventDefault()

        setBusy(true)
        setError('')

        try {
            const response = await fetch(`/api/auth/${mode}`, {
                method: 'POST',
                credentials: 'same-origin',
                headers: {
                    'Content-Type': 'application/json'
                },
                body: JSON.stringify(
                    mode === 'register'
                        ? { name: name.trim(), email: email.trim(), password }
                        : { email: email.trim(), password }
                )
            })

            const data = await response.json()

            if (!response.ok) {
                setError(
                    errors[data.error] || 'Не удалось выполнить запрос.'
                )
                return
            }

            setUser(data.user)
            setPassword('')
            dialog.current?.close()
        } catch {
            setError('Не удалось подключиться к серверу.')
        } finally {
            setBusy(false)
        }
    }

    async function logout() {
        setBusy(true)
        setHeaderError('')

        try {
            const response = await fetch('/api/auth/logout', {
                method: 'POST',
                credentials: 'same-origin'
            })

            if (!response.ok) {
                throw new Error()
            }

            setUser(null)
        } catch {
            setHeaderError('Не удалось выйти из аккаунта.')
        } finally {
            setBusy(false)
        }
    }

    return (
        <div className="auth-panel">
            {checking ? (
                <span className="auth-status">Загрузка...</span>
            ) : user ? (
                <div className="account">
                    <div className="account-details">
                        <span className="account-name">{user.name}</span>

                        <span className="account-role">
                            {user.role === 'admin'
                                ? 'Администратор'
                                : 'Покупатель'}
                        </span>
                    </div>
{user.role === 'admin' && (
    <AdminPanel onProductsChanged={onProductsChanged} />
)}
                    <button
                        className="logout-button"
                        onClick={logout}
                        disabled={busy}
                    >
                        Выйти
                    </button>
                </div>
            ) : (
                <button
                    className="login-button"
                    onClick={openDialog}
                >
                    Войти
                </button>
            )}

            {headerError && (
                <span className="auth-header-error" role="alert">
                    {headerError}
                </span>
            )}

            <dialog
                ref={dialog}
                className="auth-dialog"
                aria-labelledby="auth-title"
                onClose={() => {
                    setPassword('')
                    setError('')
                }}
                onCancel={event => {
                    if (busy) {
                        event.preventDefault()
                    }
                }}
            >
                <div className="auth-window">
                    <button
                        type="button"
                        className="auth-close"
                        aria-label="Закрыть"
                        disabled={busy}
                        onClick={() => dialog.current?.close()}
                    >
                        ×
                    </button>

                    <div className="auth-logo">
                        Hardware<span>Hub</span>
                    </div>

                    <h2 id="auth-title">
                        {mode === 'login'
                            ? 'Вход в аккаунт'
                            : 'Создание аккаунта'}
                    </h2>

                    <div className="auth-tabs">
                        <button
                            type="button"
                            className={mode === 'login' ? 'active' : ''}
                            disabled={busy}
                            onClick={() => changeMode('login')}
                        >
                            Вход
                        </button>

                        <button
                            type="button"
                            className={mode === 'register' ? 'active' : ''}
                            disabled={busy}
                            onClick={() => changeMode('register')}
                        >
                            Регистрация
                        </button>
                    </div>

                    <form className="auth-form" onSubmit={submit}>
                        {mode === 'register' && (
                            <label>
                                Имя

                                <input
                                    type="text"
                                    name="name"
                                    autoComplete="name"
                                    placeholder="Ваше имя"
                                    value={name}
                                    onChange={event => setName(event.target.value)}
                                    maxLength={50}
                                    required
                                />
                            </label>
                        )}

                        <label>
                            Электронная почта

                            <input
                                type="email"
                                name="email"
                                autoComplete="email"
                                placeholder="example@mail.ru"
                                value={email}
                                onChange={event => setEmail(event.target.value)}
                                maxLength={254}
                                required
                            />
                        </label>

                        <label>
                            Пароль

                            <input
                                type="password"
                                name="password"
                                autoComplete={
                                    mode === 'register'
                                        ? 'new-password'
                                        : 'current-password'
                                }
                                placeholder="Введите пароль"
                                value={password}
                                onChange={event => setPassword(event.target.value)}
                                minLength={mode === 'register' ? 15 : 1}
                                maxLength={128}
                                required
                            />
                        </label>

                        {mode === 'register' && (
                            <p className="password-hint">
                                Пароль должен содержать не менее 15 символов.
                            </p>
                        )}

                        {error && (
                            <div className="auth-error" role="alert">
                                {error}
                            </div>
                        )}

                        <button
                            className="auth-submit"
                            type="submit"
                            disabled={busy}
                        >
                            {busy
                                ? 'Подождите...'
                                : mode === 'login'
                                    ? 'Войти'
                                    : 'Зарегистрироваться'}
                        </button>
                    </form>
                </div>
            </dialog>
        </div>
    )
}