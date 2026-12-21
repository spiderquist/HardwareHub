import { useRef, useState } from 'react'
import './CartPanel.css'

export interface Product {
    id: number
    name: string
    brand: string
    category: string
    price: number
    stock: number
    description: string
    specs: string[]
}

export type Cart = Record<number, number>

interface OrderItem {
    productId: number
    name: string
    price: number
    quantity: number
    subtotal: number
}

interface Order {
    id: number
    createdAt: string
    items: OrderItem[]
    total: number
    status: string
}

interface CartPanelProps {
    products: Product[]
    cart: Cart
    onChange: (id: number, quantity: number) => void
    onOrderCreated: () => void
}

function formatPrice(price: number) {
    return new Intl.NumberFormat('ru-RU', {
        style: 'currency',
        currency: 'RUB',
        maximumFractionDigits: 0
    }).format(price)
}

export default function CartPanel({
    products,
    cart,
    onChange,
    onOrderCreated
}: CartPanelProps) {
    const dialog = useRef<HTMLDialogElement>(null)

    const [mode, setMode] = useState<'cart' | 'orders'>('cart')
    const [orders, setOrders] = useState<Order[]>([])
    const [error, setError] = useState('')
    const [success, setSuccess] = useState('')
    const [busy, setBusy] = useState(false)

    const items = Object.entries(cart).map(([id, quantity]) => ({
        id: Number(id),
        quantity,
        product: products.find(product => product.id === Number(id))
    }))

    const count = items.reduce(
        (sum, item) => sum + item.quantity,
        0
    )

    const total = items.reduce(
        (sum, item) =>
            sum + (item.product?.price ?? 0) * item.quantity,
        0
    )

    const validCart = items.length > 0 &&
        items.every(item =>
            item.product && item.quantity <= item.product.stock
        )

    function openCart() {
        setMode('cart')
        setError('')
        setSuccess('')
        setOrders([])

        dialog.current?.showModal()
    }

    async function loadOrders() {
        setMode('orders')
        setOrders([])
        setError('')
        setSuccess('')
        setBusy(true)

        try {
            const response = await fetch('/api/orders', {
                credentials: 'same-origin'
            })

            if (response.status === 401) {
                setError('Войдите в аккаунт, чтобы посмотреть историю заказов.')
                return
            }

            if (!response.ok) {
                throw new Error()
            }

            const data = await response.json()

            setOrders(data)
        } catch {
            setError('Не удалось загрузить историю заказов.')
        } finally {
            setBusy(false)
        }
    }

    async function checkout() {
        if (!validCart || busy) {
            return
        }

        setBusy(true)
        setError('')
        setSuccess('')

        try {
            const response = await fetch('/api/orders', {
                method: 'POST',
                credentials: 'same-origin',
                headers: {
                    'Content-Type': 'application/json'
                },
                body: JSON.stringify({
                    items: items.map(item => ({
                        productId: item.id,
                        quantity: item.quantity
                    }))
                })
            })

            if (response.status === 401) {
                setError('Закройте корзину и войдите в аккаунт для оформления заказа.')
                return
            }

            if (response.status === 409) {
                setError('Недостаточно товара на складе. Обновите страницу и измените количество.')
                return
            }

            if (!response.ok) {
                throw new Error()
            }

            const data = await response.json()

            onOrderCreated()

            setSuccess(
                `Заказ №${data.order.id} успешно оформлен!`
            )
        } catch {
            setError('Не удалось оформить заказ. Проверьте историю заказов перед повторной попыткой.')
        } finally {
            setBusy(false)
        }
    }

    return (
        <div className="cart-panel">
            <button
                className="cart-header-button"
                onClick={openCart}
            >
                Корзина

                <span className="cart-counter">
                    {count}
                </span>
            </button>

            <dialog
                ref={dialog}
                className="cart-dialog"
                aria-labelledby="cart-title"
                onCancel={event => {
                    if (busy) {
                        event.preventDefault()
                    }
                }}
                onClose={() => {
                    setOrders([])
                    setError('')
                    setSuccess('')
                }}
            >
                <div className="cart-window">
                    <div className="cart-heading">
                        <h2 id="cart-title">
                            {mode === 'cart'
                                ? 'Корзина'
                                : 'Мои заказы'}
                        </h2>

                        <button
                            className="cart-close"
                            aria-label="Закрыть"
                            disabled={busy}
                            onClick={() => dialog.current?.close()}
                        >
                            ×
                        </button>
                    </div>

                    <div className="cart-tabs">
                        <button
                            className={mode === 'cart' ? 'active' : ''}
                            disabled={busy}
                            onClick={() => {
                                setMode('cart')
                                setError('')
                                setSuccess('')
                            }}
                        >
                            Корзина
                        </button>

                        <button
                            className={mode === 'orders' ? 'active' : ''}
                            disabled={busy}
                            onClick={loadOrders}
                        >
                            Мои заказы
                        </button>
                    </div>

                    {error && (
                        <div className="cart-error" role="alert">
                            {error}
                        </div>
                    )}

                    {success && (
                        <div className="cart-success" role="status">
                            {success}
                        </div>
                    )}

                    {mode === 'cart' ? (
                        <>
                            {items.length === 0 ? (
                                <div className="cart-empty">
                                    <h3>Корзина пуста</h3>
                                    <p>Добавьте товары из каталога.</p>

                                    <button
                                        className="primary-button"
                                        onClick={() => dialog.current?.close()}
                                        disabled={busy}
                                    >
                                        Перейти к покупкам
                                    </button>
                                </div>
                            ) : (
                                <>
                                    <div className="cart-items">
                                        {items.map(item => (
                                            <div
                                                className="cart-item"
                                                key={item.id}
                                            >
                                                <div className="cart-item-details">
                                                    <span className="cart-item-category">
                                                        {item.product?.category ?? 'Товар недоступен'}
                                                    </span>

                                                    <h3>
                                                        {item.product?.name ?? `Товар №${item.id}`}
                                                    </h3>

                                                    {item.product && (
                                                        <p>
                                                            {formatPrice(item.product.price)}
                                                        </p>
                                                    )}

                                                    {(!item.product ||
                                                        item.quantity > item.product.stock) && (
                                                        <p className="cart-stock-error">
                                                            Недостаточно товара в наличии
                                                        </p>
                                                    )}

                                                    <button
                                                        className="cart-remove"
                                                        disabled={busy}
                                                        onClick={() => onChange(item.id, 0)}
                                                    >
                                                        Удалить
                                                    </button>
                                                </div>

                                                <div className="cart-item-right">
                                                    <div className="quantity-control">
                                                        <button
                                                            aria-label="Уменьшить количество"
                                                            disabled={busy}
                                                            onClick={() => onChange(
                                                                item.id,
                                                                item.quantity - 1
                                                            )}
                                                        >
                                                            −
                                                        </button>

                                                        <span>{item.quantity}</span>

                                                        <button
                                                            aria-label="Увеличить количество"
                                                            disabled={
                                                                busy ||
                                                                !item.product ||
                                                                item.quantity >= item.product.stock
                                                            }
                                                            onClick={() => onChange(
                                                                item.id,
                                                                item.quantity + 1
                                                            )}
                                                        >
                                                            +
                                                        </button>
                                                    </div>

                                                    <strong>
                                                        {formatPrice(
                                                            (item.product?.price ?? 0) * item.quantity
                                                        )}
                                                    </strong>
                                                </div>
                                            </div>
                                        ))}
                                    </div>

                                    <div className="cart-summary">
                                        <div className="cart-total">
                                            <span>Итого</span>

                                            <strong>
                                                {formatPrice(total)}
                                            </strong>
                                        </div>

                                        <button
                                            className="checkout-button"
                                            disabled={!validCart || busy}
                                            onClick={checkout}
                                        >
                                            {busy
                                                ? 'Оформление...'
                                                : 'Оформить заказ'}
                                        </button>

                                        <p className="checkout-hint">
                                            Демонстрационный заказ без онлайн-оплаты.
                                        </p>
                                    </div>
                                </>
                            )}
                        </>
                    ) : busy ? (
                        <div className="cart-empty">
                            Загрузка заказов...
                        </div>
                    ) : orders.length === 0 && !error ? (
                        <div className="cart-empty">
                            <h3>У вас пока нет заказов</h3>
                        </div>
                    ) : (
                        <div className="order-list">
                            {orders.map(order => (
                                <article
                                    className="order-card"
                                    key={order.id}
                                >
                                    <div className="order-heading">
                                        <div>
                                            <h3>Заказ №{order.id}</h3>

                                            <span>
                                                {new Date(order.createdAt).toLocaleString('ru-RU')}
                                            </span>
                                        </div>

                                        <span className="order-status">
                                            {order.status === 'created'
                                                ? 'Оформлен'
                                                : order.status}
                                        </span>
                                    </div>

                                    <div className="order-items">
                                        {order.items.map(item => (
                                            <div
                                                className="order-item"
                                                key={item.productId}
                                            >
                                                <div>
                                                    <strong>{item.name}</strong>
                                                    <p>{item.quantity} шт.</p>
                                                </div>

                                                <strong>
                                                    {formatPrice(item.subtotal)}
                                                </strong>
                                            </div>
                                        ))}
                                    </div>

                                    <div className="order-total">
                                        <span>Итого</span>
                                        <strong>{formatPrice(order.total)}</strong>
                                    </div>
                                </article>
                            ))}
                        </div>
                    )}
                </div>
            </dialog>
        </div>
    )
}