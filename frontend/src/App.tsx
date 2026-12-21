import { useEffect, useMemo, useState } from 'react'
import AuthPanel from './AuthPanel'
import CartPanel from './CartPanel'
import type { Cart, Product } from './CartPanel'
import './App.css'

const formatPrice = (price: number) => {
    return new Intl.NumberFormat('ru-RU', {
        style: 'currency',
        currency: 'RUB',
        maximumFractionDigits: 0
    }).format(price)
}

function loadCart(): Cart {
    try {
        const saved = JSON.parse(
            localStorage.getItem('hardwarehub-cart') || '{}'
        )

        const result: Cart = {}

        if (saved && typeof saved === 'object' && !Array.isArray(saved)) {
            for (const [id, quantity] of Object.entries(saved)) {
                const productId = Number(id)

                if (
                    Number.isSafeInteger(productId) &&
                    productId > 0 &&
                    typeof quantity === 'number' &&
                    Number.isInteger(quantity) &&
                    quantity > 0 &&
                    quantity <= 1000
                ) {
                    result[productId] = quantity
                }
            }
        }

        return result
    } catch {
        return {}
    }
}

interface ProductCardProps {
    product: Product
    quantity: number
    onAdd: () => void
}

function ProductCard({
    product,
    quantity,
    onAdd
}: ProductCardProps) {
    return (
        <article className="product-card">
            <div className="product-category">
                {product.category}
            </div>

            <div className="product-brand">
                {product.brand}
            </div>

            <h2>{product.name}</h2>

            <p className="product-description">
                {product.description}
            </p>

            <ul className="product-specs">
                {product.specs.map(spec => (
                    <li key={spec}>{spec}</li>
                ))}
            </ul>

            <div className="product-bottom">
                <strong className="product-price">
                    {formatPrice(product.price)}
                </strong>

                <span className={
                    product.stock > 0
                        ? 'stock available'
                        : 'stock unavailable'
                }>
                    {product.stock > 0
                        ? `В наличии: ${product.stock} шт.`
                        : 'Нет в наличии'}
                </span>

                <button
                    className="add-cart-button"
                    disabled={
                        product.stock === 0 ||
                        quantity >= product.stock
                    }
                    onClick={onAdd}
                >
                    {product.stock === 0
                        ? 'Нет в наличии'
                        : quantity >= product.stock
                            ? `В корзине: ${quantity} шт.`
                            : quantity > 0
                                ? `В корзине: ${quantity} шт. +`
                                : 'В корзину'}
                </button>
            </div>
        </article>
    )
}

function App() {
    const [products, setProducts] = useState<Product[]>([])
    const [cart, setCart] = useState<Cart>(loadCart)
    const [search, setSearch] = useState('')
    const [category, setCategory] = useState('')
    const [brand, setBrand] = useState('')
    const [sort, setSort] = useState('default')
    const [inStock, setInStock] = useState(false)
    const [loading, setLoading] = useState(true)
    const [error, setError] = useState('')
    const [attempt, setAttempt] = useState(0)

    useEffect(() => {
        try {
            localStorage.setItem(
                'hardwarehub-cart',
                JSON.stringify(cart)
            )
        } catch {
            return
        }
    }, [cart])

    useEffect(() => {
        const controller = new AbortController()

        fetch('/api/products', {
            signal: controller.signal
        })
            .then(response => {
                if (!response.ok) {
                    throw new Error('Ошибка загрузки каталога')
                }

                return response.json()
            })
            .then((data: Product[]) => {
                setProducts(data)
                setLoading(false)
            })
            .catch(() => {
                if (!controller.signal.aborted) {
                    setError('Не удалось загрузить каталог. Проверьте подключение к серверу.')
                    setLoading(false)
                }
            })

        return () => controller.abort()
    }, [attempt])

    const categories = [...new Set(
        products.map(product => product.category)
    )].sort()

    const brands = [...new Set(
        products.map(product => product.brand)
    )].sort()

    const filteredProducts = useMemo(() => {
        const query = search.trim().toLowerCase()

        const result = products.filter(product => {
            const matchesSearch = [
                product.name,
                product.brand,
                product.category,
                ...product.specs
            ].join(' ').toLowerCase().includes(query)

            const matchesCategory =
                !category || product.category === category

            const matchesBrand =
                !brand || product.brand === brand

            const matchesStock =
                !inStock || product.stock > 0

            return matchesSearch &&
                matchesCategory &&
                matchesBrand &&
                matchesStock
        })

        if (sort === 'price-asc') {
            result.sort((a, b) => a.price - b.price)
        }

        if (sort === 'price-desc') {
            result.sort((a, b) => b.price - a.price)
        }

        if (sort === 'name') {
            result.sort((a, b) => a.name.localeCompare(b.name))
        }

        return result
    }, [products, search, category, brand, sort, inStock])

    function changeCart(id: number, quantity: number) {
        setCart(previous => {
            const updated = { ...previous }

            if (quantity <= 0) {
                delete updated[id]
                return updated
            }

            const product = products.find(item => item.id === id)

            if (
                quantity > (previous[id] || 0) &&
                (!product || quantity > product.stock || quantity > 1000)
            ) {
                return previous
            }

            updated[id] = quantity

            return updated
        })
    }

    function resetFilters() {
        setSearch('')
        setCategory('')
        setBrand('')
        setSort('default')
        setInStock(false)
    }

    function retry() {
        setLoading(true)
        setError('')
        setAttempt(previous => previous + 1)
    }

    function orderCreated() {
        setCart({})
        retry()
    }

    return (
        <>
            <header className="header">
                <div className="header-content">
                    <a className="logo" href="#">
                        Hardware<span>Hub</span>
                    </a>

                    <nav>
                        <a href="#catalog">Каталог</a>
                    </nav>

                    <CartPanel
                        products={products}
                        cart={cart}
                        onChange={changeCart}
                        onOrderCreated={orderCreated}
                    />

                    <AuthPanel onProductsChanged={retry} />
                </div>
            </header>

            <main className="container" id="catalog">
                <section className="page-heading">
                    <h1>Каталог комплектующих</h1>
                    <p>
                        Подберите комплектующие для своего компьютера
                    </p>
                </section>

                <div className="catalog-layout">
                    <aside className="filters">
                        <div className="filters-heading">
                            <h2>Фильтры</h2>

                            <button
                                className="reset-button"
                                onClick={resetFilters}
                            >
                                Сбросить
                            </button>
                        </div>

                        <div className="filter-group">
                            <label htmlFor="category">
                                Категория
                            </label>

                            <select
                                id="category"
                                value={category}
                                onChange={event => setCategory(event.target.value)}
                            >
                                <option value="">
                                    Все категории
                                </option>

                                {categories.map(item => (
                                    <option key={item} value={item}>
                                        {item}
                                    </option>
                                ))}
                            </select>
                        </div>

                        <div className="filter-group">
                            <label htmlFor="brand">
                                Производитель
                            </label>

                            <select
                                id="brand"
                                value={brand}
                                onChange={event => setBrand(event.target.value)}
                            >
                                <option value="">
                                    Все производители
                                </option>

                                {brands.map(item => (
                                    <option key={item} value={item}>
                                        {item}
                                    </option>
                                ))}
                            </select>
                        </div>

                        <label className="checkbox-label">
                            <input
                                type="checkbox"
                                checked={inStock}
                                onChange={event => setInStock(event.target.checked)}
                            />

                            Только в наличии
                        </label>
                    </aside>

                    <section className="catalog">
                        <div className="catalog-toolbar">
                            <input
                                className="search-input"
                                type="search"
                                aria-label="Поиск товаров"
                                placeholder="Поиск комплектующих..."
                                value={search}
                                onChange={event => setSearch(event.target.value)}
                            />

                            <select
                                className="sort-select"
                                aria-label="Сортировка товаров"
                                value={sort}
                                onChange={event => setSort(event.target.value)}
                            >
                                <option value="default">
                                    По умолчанию
                                </option>

                                <option value="price-asc">
                                    Сначала дешевле
                                </option>

                                <option value="price-desc">
                                    Сначала дороже
                                </option>

                                <option value="name">
                                    По названию
                                </option>
                            </select>
                        </div>

                        {loading ? (
                            <div className="message">
                                Загрузка каталога...
                            </div>
                        ) : error ? (
                            <div className="message">
                                <p>{error}</p>

                                <button
                                    className="primary-button"
                                    onClick={retry}
                                >
                                    Повторить
                                </button>
                            </div>
                        ) : (
                            <>
                                <p className="product-count">
                                    Найдено товаров: {filteredProducts.length}
                                </p>

                                {filteredProducts.length > 0 ? (
                                    <div className="products-grid">
                                        {filteredProducts.map(product => (
                                            <ProductCard
                                                key={product.id}
                                                product={product}
                                                quantity={cart[product.id] || 0}
                                                onAdd={() => changeCart(
                                                    product.id,
                                                    (cart[product.id] || 0) + 1
                                                )}
                                            />
                                        ))}
                                    </div>
                                ) : (
                                    <div className="message">
                                        <h2>Товары не найдены</h2>

                                        <p>
                                            Попробуйте изменить параметры поиска.
                                        </p>

                                        <button
                                            className="primary-button"
                                            onClick={resetFilters}
                                        >
                                            Сбросить фильтры
                                        </button>
                                    </div>
                                )}
                            </>
                        )}
                    </section>
                </div>
            </main>

            <footer className="footer">
                HardwareHub © 2026
            </footer>
        </>
    )
}

export default App