import { useRef, useState } from 'react'
import type { FormEvent } from 'react'
import type { Product } from './CartPanel'
import './AdminPanel.css'

interface Order {
    id: number
    userId: string
    createdAt: string
    status: string
    total: number
    items: {
        productId: number
        name: string
        price: number
        quantity: number
        subtotal: number
    }[]
}

const emptyForm = {
    name: '',
    brand: '',
    category: '',
    description: '',
    price: '',
    stock: '0',
    specs: ''
}

const formatPrice = (price: number) =>
    new Intl.NumberFormat('ru-RU', {
        style: 'currency',
        currency: 'RUB',
        maximumFractionDigits: 0
    }).format(price)

async function request<T>(url: string, options?: RequestInit): Promise<T> {
    const response = await fetch(url, {
        ...options,
        headers: {
            'Content-Type': 'application/json'
        },
        credentials: 'same-origin'
    })

    const data = await response.json()

    if (!response.ok) {
        throw new Error(data.error || 'Ошибка выполнения операции')
    }

    return data
}

function AdminPanel({
    onProductsChanged
}: {
    onProductsChanged: () => void
}) {
    const dialog = useRef<HTMLDialogElement>(null)

    const [tab, setTab] = useState<'products' | 'orders'>('products')
    const [products, setProducts] = useState<Product[]>([])
    const [orders, setOrders] = useState<Order[]>([])
    const [form, setForm] = useState(emptyForm)
    const [editingId, setEditingId] = useState<number | null>(null)
    const [busy, setBusy] = useState(false)
    const [error, setError] = useState('')
    const [message, setMessage] = useState('')

    async function loadData() {
        const [productData, orderData] = await Promise.all([
            request<Product[]>('/api/admin/products'),
            request<Order[]>('/api/admin/orders')
        ])

        setProducts(productData)
        setOrders(orderData)
    }

    async function execute(action: () => Promise<void>) {
        setBusy(true)
        setError('')
        setMessage('')

        try {
            await action()
        } catch (error) {
            setError(error instanceof Error
                ? error.message
                : 'Произошла ошибка')
        } finally {
            setBusy(false)
        }
    }

    function openPanel() {
        dialog.current?.showModal()
        void execute(loadData)
    }

    function resetForm() {
        setEditingId(null)
        setForm(emptyForm)
    }

    function editProduct(product: Product) {
        setEditingId(product.id)

        setForm({
            name: product.name,
            brand: product.brand,
            category: product.category,
            description: product.description,
            price: String(product.price),
            stock: String(product.stock),
            specs: product.specs.join('\n')
        })
    }

    async function saveProduct(event: FormEvent<HTMLFormElement>) {
        event.preventDefault()

        await execute(async () => {
            const body = {
                name: form.name.trim(),
                brand: form.brand.trim(),
                category: form.category.trim(),
                description: form.description.trim(),
                price: Number(form.price),
                stock: Number(form.stock),
                specs: form.specs.split('\n')
                    .map(item => item.trim())
                    .filter(Boolean)
            }

            await request(
                editingId === null
                    ? '/api/admin/products'
                    : `/api/admin/products/${editingId}`,
                {
                    method: editingId === null ? 'POST' : 'PUT',
                    body: JSON.stringify(body)
                }
            )

            resetForm()
            onProductsChanged()
            await loadData()
            setMessage('Товар успешно сохранён')
        })
    }

    async function deleteProduct(product: Product) {
        if (!window.confirm(`Удалить товар ${product.name}?`)) {
            return
        }

        await execute(async () => {
            await request(`/api/admin/products/${product.id}`, {
                method: 'DELETE'
            })

            if (editingId === product.id) {
                resetForm()
            }

            onProductsChanged()
            await loadData()
            setMessage('Товар удалён')
        })
    }

    async function changeStatus(id: number, status: string) {
        await execute(async () => {
            await request(`/api/admin/orders/${id}`, {
                method: 'PUT',
                body: JSON.stringify({ status })
            })

            await loadData()
            setMessage('Статус заказа обновлён')
        })
    }

    return (
        <>
            <button
                className="admin-header-button"
                onClick={openPanel}
            >
                Управление
            </button>

            <dialog className="admin-dialog" ref={dialog}>
                <div className="admin-heading">
                    <div>
                        <h2>Панель администратора</h2>
                        <p>Управление магазином HardwareHub</p>
                    </div>

                    <button
                        className="admin-close"
                        onClick={() => dialog.current?.close()}
                        aria-label="Закрыть"
                    >
                        ×
                    </button>
                </div>

                <div className="admin-tabs">
                    <button
                        className={tab === 'products' ? 'active' : ''}
                        onClick={() => setTab('products')}
                    >
                        Товары
                    </button>

                    <button
                        className={tab === 'orders' ? 'active' : ''}
                        onClick={() => setTab('orders')}
                    >
                        Заказы
                    </button>
                </div>

                {error && <p className="admin-error">{error}</p>}
                {message && <p className="admin-success">{message}</p>}
                {busy && <p>Загрузка...</p>}

                {tab === 'products' ? (
                    <div className="admin-layout">
                        <form
                            className="admin-form"
                            onSubmit={saveProduct}
                        >
                            <h3>
                                {editingId === null
                                    ? 'Добавление товара'
                                    : 'Редактирование товара'}
                            </h3>

                            <label>
                                Название
                                <input
                                    required
                                    value={form.name}
                                    onChange={event => setForm({
                                        ...form,
                                        name: event.target.value
                                    })}
                                />
                            </label>

                            <label>
                                Производитель
                                <input
                                    required
                                    value={form.brand}
                                    onChange={event => setForm({
                                        ...form,
                                        brand: event.target.value
                                    })}
                                />
                            </label>

                            <label>
                                Категория
                                <input
                                    required
                                    value={form.category}
                                    onChange={event => setForm({
                                        ...form,
                                        category: event.target.value
                                    })}
                                />
                            </label>

                            <div className="admin-fields">
                                <label>
                                    Цена, ₽
                                    <input
                                        required
                                        type="number"
                                        min="1"
                                        max="1000000000"
                                        value={form.price}
                                        onChange={event => setForm({
                                            ...form,
                                            price: event.target.value
                                        })}
                                    />
                                </label>

                                <label>
                                    Количество
                                    <input
                                        required
                                        type="number"
                                        min="0"
                                        max="1000000"
                                        value={form.stock}
                                        onChange={event => setForm({
                                            ...form,
                                            stock: event.target.value
                                        })}
                                    />
                                </label>
                            </div>

                            <label>
                                Описание
                                <textarea
                                    required
                                    rows={3}
                                    value={form.description}
                                    onChange={event => setForm({
                                        ...form,
                                        description: event.target.value
                                    })}
                                />
                            </label>

                            <label>
                                Характеристики
                                <textarea
                                    rows={4}
                                    placeholder="Каждая характеристика с новой строки"
                                    value={form.specs}
                                    onChange={event => setForm({
                                        ...form,
                                        specs: event.target.value
                                    })}
                                />
                            </label>

                            <button
                                className="primary-button"
                                disabled={busy}
                                type="submit"
                            >
                                {editingId === null
                                    ? 'Добавить товар'
                                    : 'Сохранить изменения'}
                            </button>

                            {editingId !== null && (
                                <button
                                    type="button"
                                    className="admin-secondary"
                                    onClick={resetForm}
                                >
                                    Отменить
                                </button>
                            )}
                        </form>

                        <div className="admin-products">
                            <h3>Товары ({products.length})</h3>

                            {products.map(product => (
                                <article
                                    className="admin-product"
                                    key={product.id}
                                >
                                    <small>{product.category}</small>
                                    <strong>{product.name}</strong>

                                    <span>
                                        {formatPrice(product.price)}
                                        {' · '}
                                        Остаток: {product.stock}
                                    </span>

                                    <div className="admin-actions">
                                        <button
                                            className="admin-secondary"
                                            disabled={busy}
                                            onClick={() => editProduct(product)}
                                        >
                                            Изменить
                                        </button>

                                        <button
                                            className="admin-danger"
                                            disabled={busy}
                                            onClick={() => deleteProduct(product)}
                                        >
                                            Удалить
                                        </button>
                                    </div>
                                </article>
                            ))}
                        </div>
                    </div>
                ) : (
                    <div className="admin-orders">
                        <h3>Все заказы ({orders.length})</h3>

                        {orders.length === 0 && (
                            <p>Заказов пока нет</p>
                        )}

                        {orders.map(order => (
                            <article
                                className="admin-order"
                                key={order.id}
                            >
                                <div className="admin-order-heading">
                                    <strong>Заказ №{order.id}</strong>

                                    <select
                                        value={order.status}
                                        disabled={busy}
                                        onChange={event => changeStatus(
                                            order.id,
                                            event.target.value
                                        )}
                                    >
                                        <option value="created">
                                            Оформлен
                                        </option>
                                        <option value="processing">
                                            В обработке
                                        </option>
                                        <option value="completed">
                                            Выполнен
                                        </option>
                                    </select>
                                </div>

                                <small>
                                    {new Date(order.createdAt)
                                        .toLocaleString('ru-RU')}
                                </small>

                                <small>Покупатель: {order.userId}</small>

                                {order.items.map(item => (
                                    <div
                                        className="admin-order-item"
                                        key={item.productId}
                                    >
                                        <span>
                                            {item.name} × {item.quantity}
                                        </span>
                                        <strong>
                                            {formatPrice(item.subtotal)}
                                        </strong>
                                    </div>
                                ))}

                                <strong className="admin-order-total">
                                    Итого: {formatPrice(order.total)}
                                </strong>
                            </article>
                        ))}
                    </div>
                )}
            </dialog>
        </>
    )
}

export default AdminPanel