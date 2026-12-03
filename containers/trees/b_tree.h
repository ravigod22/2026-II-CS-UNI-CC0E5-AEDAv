/**
 * @file b_tree.h
 * @ingroup containers
 * @brief Árbol B (B-Tree) genérico y thread-safe sobre la arquitectura `core/` (Traits + Mixins).
 *
 * Se organiza en 3 capas, igual que `binary_tree.h`:
 *  1. `BTreePage`     : un nodo del árbol (claves + hijos) y las operaciones locales
 *                       (split, merge, borrow).
 *  2. `BTreeIterator` : recorrido en orden (in-order) con una pila de (página, índice).
 *  3. `BaseBTree`     : el contenedor; decide CUÁNDO dividir/fusionar y se conecta con
 *                       `GeneralContainer` (mutex, mixins, push_back, clear, begin, end).
 *
 * Contrato:
 *  - Orden `m`: cada página tiene como máximo `m` hijos, es decir `m-1` claves.
 *  - Toda página excepto la raíz tiene como mínimo `ceil(m/2) - 1` claves.
 *  - Claves únicas: insertar una clave ya existente no hace nada.
 *  - Todas las hojas están a la misma profundidad.
 */

#ifndef __B_TREE_H__
#define __B_TREE_H__
#include <vector>   // std::vector (pila del iterador)
#include <utility>  // std::pair
#include <ostream>
#include <string>
#include "../core/general_container.h"
#include "../core/general_node.h"
#include "../core/general_iterator.h"
#include "../core/mixins.h"
#include "../vector.h"

// ============================================================================
// 1. Página
// ============================================================================

/**
 * @class BTreePage
 * @brief Página (nodo) de un árbol B.
 *
 * Guarda hasta `order` claves y `order + 1` hijos: una posición más de lo permitido
 * para poder insertar primero y dividir después (estado de desborde temporal).
 * Una página es hoja si no tiene hijo en la posición 0.
 */
template <typename T>
class BTreePage {
public:
    using value_type = T;
    using Node       = GeneralNode<T>;
    using MySelf     = BTreePage<T>;
private:
    size_t   m_order    = 3;        /**< Máximo de hijos por página. */
    size_t   m_size     = 0;        /**< Número actual de claves. */
    Node*    m_keys     = nullptr;  /**< Claves ordenadas: capacidad `m_order`. */
    MySelf** m_children = nullptr;  /**< Hijos: capacidad `m_order + 1`. */

public:
    explicit BTreePage(size_t order) : m_order(order) {
        m_keys     = new Node[m_order];
        m_children = new MySelf*[m_order + 1]();   // () -> todos en nullptr
    }
    // Una página es dueña de sus hijos: no se copia, se reconstruye (ver BaseBTree).
    BTreePage(const BTreePage&)            = delete;
    BTreePage& operator=(const BTreePage&) = delete;

    /** @brief Libera recursivamente todos los subárboles. */
    ~BTreePage() {
        for (size_t i = 0; i <= m_size; ++i)
            delete m_children[i];
        delete[] m_children;
        delete[] m_keys;
    }

    size_t size()   const { return m_size; }
    bool   empty()  const { return m_size == 0; }
    bool   isLeaf() const { return m_children[0] == nullptr; }

    /** @brief Mínimo de claves permitido en una página que no es raíz: ceil(m/2) - 1. */
    size_t minKeys()    const { return (m_order + 1) / 2 - 1; }
    /** @brief Hay desborde cuando se llega a `m` claves (el máximo es `m-1`). */
    bool   isOverflow() const { return m_size >= m_order; }
    /** @brief Hay subdesborde cuando quedan menos claves que el mínimo. */
    bool   isUnderflow()const { return m_size < minKeys(); }

    Node&       key(size_t i)         { return m_keys[i]; }
    const Node& key(size_t i)   const { return m_keys[i]; }
    MySelf*     child(size_t i) const { return m_children[i]; }
    void        setChild(size_t i, MySelf* page) { m_children[i] = page; }

    /**
     * @brief Búsqueda binaria: primera posición cuya clave NO es menor que `value`
     *        según `Compare` (equivale a `lower_bound`).
     */
    template <typename Compare>
    size_t findPlace(const T& value, Compare comp) const {
        size_t lo = 0, hi = m_size;
        while (lo < hi) {
            size_t mid = lo + (hi - lo) / 2;
            if (comp(m_keys[mid].getValue(), value)) lo = mid + 1;
            else                                     hi = mid;
        }
        return lo;
    }

    /**
     * @brief Inserta `node` en la posición `i` y `rightChild` a su derecha (posición `i+1`).
     *        Desplaza claves e hijos una posición a la derecha.
     */
    void insertAt(size_t i, const Node& node, MySelf* rightChild = nullptr) {
        for (size_t j = m_size; j > i; --j)
            m_keys[j] = m_keys[j - 1];
        for (size_t j = m_size + 1; j > i + 1; --j)
            m_children[j] = m_children[j - 1];
        m_keys[i]         = node;
        m_children[i + 1] = rightChild;
        ++m_size;
    }

    /**
     * @brief Quita la clave `i` y el hijo a su derecha (`i+1`), desplazando a la izquierda.
     * @return La clave quitada. El hijo quitado NO se libera: queda a cargo de quien llama.
     */
    Node removeAt(size_t i) {
        Node out = m_keys[i];
        for (size_t j = i; j + 1 < m_size; ++j)
            m_keys[j] = m_keys[j + 1];
        for (size_t j = i + 1; j < m_size; ++j)
            m_children[j] = m_children[j + 1];
        m_children[m_size] = nullptr;
        --m_size;
        return out;
    }

    /**
     * @brief Divide el hijo `i`, que está desbordado (tiene `m` claves).
     *
     * La clave del medio sube a esta página; las claves de la derecha pasan a una
     * página nueva que queda como hijo `i+1`.
     *
     *   padre: [ ... ]            padre: [ ... B ... ]
     *             |        ==>             /     \
     *   hijo : [A B C]                  [A]       [C]
     */
    void splitChild(size_t i) {
        MySelf* left  = m_children[i];
        size_t  mid   = left->m_size / 2;
        MySelf* right = new MySelf(m_order);

        right->m_size = left->m_size - mid - 1;
        for (size_t j = 0; j < right->m_size; ++j)
            right->m_keys[j] = left->m_keys[mid + 1 + j];
        for (size_t j = 0; j <= right->m_size; ++j) {
            right->m_children[j] = left->m_children[mid + 1 + j];
            left->m_children[mid + 1 + j] = nullptr;
        }
        Node up = left->m_keys[mid];
        left->m_size = mid;
        insertAt(i, up, right);
    }

    /**
     * @brief El hijo `i` toma prestada una clave de su hermano izquierdo, pasando por el padre.
     *
     *   padre: [ ... P ... ]          padre: [ ... L2 ... ]
     *           /       \      ==>            /        \
     *    [L1 L2]        [C]            [L1]         [P C]
     */
    void borrowFromLeft(size_t i) {
        MySelf* c = m_children[i];
        MySelf* l = m_children[i - 1];
        // abrir hueco en la posición 0 de c
        for (size_t j = c->m_size; j > 0; --j)
            c->m_keys[j] = c->m_keys[j - 1];
        for (size_t j = c->m_size + 1; j > 0; --j)
            c->m_children[j] = c->m_children[j - 1];
        c->m_keys[0]     = m_keys[i - 1];
        c->m_children[0] = l->m_children[l->m_size];
        ++c->m_size;

        m_keys[i - 1] = l->m_keys[l->m_size - 1];
        l->m_children[l->m_size] = nullptr;
        --l->m_size;
    }

    /**
     * @brief El hijo `i` toma prestada una clave de su hermano derecho, pasando por el padre.
     *
     *   padre: [ ... P ... ]          padre: [ ... R1 ... ]
     *           /       \      ==>            /        \
     *        [C]      [R1 R2]             [C P]       [R2]
     */
    void borrowFromRight(size_t i) {
        MySelf* c = m_children[i];
        MySelf* r = m_children[i + 1];
        c->m_keys[c->m_size]         = m_keys[i];
        c->m_children[c->m_size + 1] = r->m_children[0];
        ++c->m_size;

        m_keys[i] = r->m_keys[0];
        for (size_t j = 0; j + 1 < r->m_size; ++j)
            r->m_keys[j] = r->m_keys[j + 1];
        for (size_t j = 0; j < r->m_size; ++j)
            r->m_children[j] = r->m_children[j + 1];
        r->m_children[r->m_size] = nullptr;
        --r->m_size;
    }

    /**
     * @brief Fusiona el hijo `i`, la clave `i` del padre y el hijo `i+1` en el hijo `i`.
     *
     *   padre: [ ... P ... ]          padre: [ ... ]
     *           /       \      ==>              |
     *         [A]       [B]                 [A P B]
     */
    void mergeChildren(size_t i) {
        MySelf* l = m_children[i];
        MySelf* r = m_children[i + 1];

        l->m_keys[l->m_size] = m_keys[i];
        for (size_t j = 0; j < r->m_size; ++j)
            l->m_keys[l->m_size + 1 + j] = r->m_keys[j];
        for (size_t j = 0; j <= r->m_size; ++j) {
            l->m_children[l->m_size + 1 + j] = r->m_children[j];
            r->m_children[j] = nullptr;
        }
        l->m_size += 1 + r->m_size;
        r->m_size = 0;
        removeAt(i);      // quita la clave i y el puntero a r (hijo i+1)
        delete r;         // r ya no tiene hijos: se libera solo la página
    }
};

// ============================================================================
// 2. Iterador (in-order)
// ============================================================================

/**
 * @class BTreeIterator
 * @brief Recorre las claves del árbol B en orden ascendente según `Compare`.
 *
 * Usa una pila de pares (página, índice de la próxima clave a visitar en esa página).
 * El tope de la pila es siempre la clave actual (`m_ptr`).
 */
template <typename T>
class BTreeIterator : public GeneralIterator<BTreeIterator<T>, GeneralNode<T>> {
public:
    using Parent = GeneralIterator<BTreeIterator<T>, GeneralNode<T>>;
    using Page   = BTreePage<T>;
    using Parent::m_ptr;
private:
    std::vector<std::pair<Page*, size_t>> m_stack;

    /** @brief Baja por el hijo más a la izquierda apilando cada página visitada. */
    void descendLeft(Page* page) {
        while (page) {
            m_stack.push_back({page, 0});
            page = page->child(0);
        }
    }
    /** @brief Hace que `m_ptr` apunte a la clave del tope de la pila (o `nullptr` si terminó). */
    void syncPtr() {
        if (m_stack.empty()) { m_ptr = nullptr; return; }
        auto [page, idx] = m_stack.back();
        m_ptr = &page->key(idx);
    }
public:
    /** @brief Construye un iterador al menor elemento de `root` (o `end()` si `root` es nulo/vacío). */
    explicit BTreeIterator(Page* root = nullptr) : Parent(nullptr) {
        if (root && !root->empty()) descendLeft(root);
        syncPtr();
    }

    /**
     * @brief Avanza a la siguiente clave en orden.
     *
     * Tras visitar la clave `idx` de `page`, lo siguiente es el subárbol `idx+1`
     * (todo lo que está entre la clave `idx` y la `idx+1`) y luego la clave `idx+1`.
     */
    BTreeIterator& operator++() {
        if (m_stack.empty()) return *this;
        auto [page, idx] = m_stack.back();
        m_stack.pop_back();
        if (idx + 1 < page->size())
            m_stack.push_back({page, idx + 1});
        descendLeft(page->child(idx + 1));
        syncPtr();
        return *this;
    }
};

// ============================================================================
// 3. Traits y contenedor
// ============================================================================

template <typename T>
struct BTreeTraits {
    using Node            = GeneralNode<T>;
    using ForwardIterator = BTreeIterator<T>;
};

template <typename T>
struct BTreeAscTraits : public AscendingTraits<T>, public BTreeTraits<T> {};

template <typename T>
struct BTreeDescTraits : public DescendingTraits<T>, public BTreeTraits<T> {};

template <typename Traits, template <typename> typename... Mixins>
class BaseBTree;

/** @brief Árbol B con los mixins de consulta, impresión y lectura. */
template <typename Traits>
using BTree = BaseBTree<Traits, Callable, Applicable, Searchable, Printable, Readable>;

/**
 * @class BaseBTree
 * @brief Árbol B: claves únicas, ordenadas según `Traits::Compare`, cada una con su `Ref`.
 *
 * @tparam Traits Rasgos del árbol (`BTreeAscTraits` o `BTreeDescTraits`).
 * @tparam Mixins Mixins aplicados al contenedor.
 */
template <typename Traits, template <typename> typename... Mixins>
class BaseBTree : public GeneralContainer<Traits, Mixins...> {
public:
    using MySelf  = BaseBTree;
    using Parent  = GeneralContainer<Traits, Mixins...>;
    using typename Parent::value_type;
    using typename Parent::Node;
    using typename Parent::ForwardIterator;
    using Compare = typename Traits::Compare;
    using Page    = BTreePage<value_type>;
protected:
    using Parent::m_mutex;
    size_t m_order = 3;        /**< Máximo de hijos por página (mínimo 3). */
    size_t m_count = 0;        /**< Número total de claves. */
    Page*  m_pRoot = nullptr;  /**< Raíz del árbol. */

    static bool equal(const value_type& a, const value_type& b) {
        return !Compare()(a, b) && !Compare()(b, a);
    }

    bool insert(Page* page, const value_type& value, Ref ref);
    bool remove(Page* page, const value_type& value);
    Node removeMax(Page* page);
    void fixUnderflow(Page* parent, size_t i);
    void printPage(std::ostream& os, const Page* page, const std::string& prefix, bool last, bool root) const;

public:
    explicit BaseBTree(size_t order = 3) : m_order(order < 3 ? 3 : order) {}
    BaseBTree(const BaseBTree& other) : m_order(other.m_order) { this->copy_from(other); }
    BaseBTree(BaseBTree&& other) noexcept : m_order(other.m_order) { *this = std::move(other); }
    virtual ~BaseBTree() { clear(); }

    BaseBTree& operator=(const BaseBTree& other) {
        if (this != &other) {
            m_order = other.m_order;   // el orden se fija antes de reinsertar
            this->copy_from(other);
        }
        return *this;
    }
    BaseBTree& operator=(BaseBTree&& other) noexcept {
        this->move_from(other, [&] {
            m_order = other.m_order;
            m_count = std::exchange(other.m_count, 0);
            m_pRoot = std::exchange(other.m_pRoot, nullptr);
        });
        return *this;
    }

    /** @brief Inserta `(value, ref)`. Si `value` ya existe, no hace nada. */
    void push_back(const value_type& value, Ref ref = 0) override;
    /** @brief Elimina `value`. @return `true` si existía. */
    bool remove(const value_type& value);
    /** @brief Busca `value`. @return Puntero al nodo, o `nullptr` si no existe. */
    const Node* find(const value_type& value) const;
    bool contains(const value_type& value) const { return find(value) != nullptr; }

    /** @brief Vacía el árbol. */
    void clear() override {
        std::lock_guard lock(m_mutex);
        delete m_pRoot;
        m_pRoot = nullptr;
        m_count = 0;
    }
    /** @brief Reordena el árbol tras modificar valores con `ApplyFunction` (reinserta todo). */
    void rebuild() override;

    size_t size()  const { std::lock_guard lock(m_mutex); return m_count; }
    size_t order() const { return m_order; }
    /** @brief Número de niveles (0 si está vacío). */
    size_t height() const;

    /** @brief Dibuja la estructura de páginas del árbol, una página por línea. */
    std::ostream& print_tree(std::ostream& os) const;

    ForwardIterator begin() const override { return ForwardIterator(m_pRoot); }
    ForwardIterator end()   const override { return ForwardIterator(nullptr); }
};

// ------------------------------- Inserción ----------------------------------

template <typename Traits, template <typename> typename... Mixins>
void BaseBTree<Traits, Mixins...>::push_back(const value_type& value, Ref ref) {
    std::lock_guard lock(m_mutex);
    if (!m_pRoot) m_pRoot = new Page(m_order);
    if (!insert(m_pRoot, value, ref)) return;   // ya existía
    ++m_count;
    // La raíz desbordada se divide creando una raíz nueva: así crece el árbol (hacia arriba).
    if (m_pRoot->isOverflow()) {
        Page* newRoot = new Page(m_order);
        newRoot->setChild(0, m_pRoot);
        newRoot->splitChild(0);
        m_pRoot = newRoot;
    }
}

/** @return `false` si la clave ya existía. Deja a `page` posiblemente desbordada. */
template <typename Traits, template <typename> typename... Mixins>
bool BaseBTree<Traits, Mixins...>::insert(Page* page, const value_type& value, Ref ref) {
    size_t i = page->findPlace(value, Compare());
    if (i < page->size() && equal(page->key(i).getValue(), value))
        return false;
    if (page->isLeaf()) {
        page->insertAt(i, Node(value, ref));
        return true;
    }
    Page* child = page->child(i);
    if (!insert(child, value, ref)) return false;
    if (child->isOverflow()) page->splitChild(i);   // el padre arregla al hijo
    return true;
}

// ------------------------------- Eliminación --------------------------------

template <typename Traits, template <typename> typename... Mixins>
bool BaseBTree<Traits, Mixins...>::remove(const value_type& value) {
    std::lock_guard lock(m_mutex);
    if (!m_pRoot || !remove(m_pRoot, value)) return false;
    --m_count;
    // La raíz vacía desaparece: así decrece el árbol (desde arriba).
    if (m_pRoot->empty()) {
        Page* old = m_pRoot;
        m_pRoot = old->child(0);       // nullptr si era hoja
        old->setChild(0, nullptr);     // para que el destructor no libere al nuevo root
        delete old;
    }
    return true;
}

/** @return `true` si encontró y borró `value`. Deja a `page` posiblemente en subdesborde. */
template <typename Traits, template <typename> typename... Mixins>
bool BaseBTree<Traits, Mixins...>::remove(Page* page, const value_type& value) {
    size_t i = page->findPlace(value, Compare());
    bool found = i < page->size() && equal(page->key(i).getValue(), value);

    if (page->isLeaf()) {
        if (!found) return false;
        page->removeAt(i);
        return true;
    }
    if (found) {
        // Nodo interno: se reemplaza por su predecesor (la mayor clave del subárbol izquierdo).
        page->key(i) = removeMax(page->child(i));
    } else if (!remove(page->child(i), value)) {
        return false;
    }
    fixUnderflow(page, i);
    return true;
}

template <typename Traits, template <typename> typename... Mixins>
auto BaseBTree<Traits, Mixins...>::removeMax(Page* page) -> Node {
    if (page->isLeaf())
        return page->removeAt(page->size() - 1);
    size_t last = page->size();
    Node max = removeMax(page->child(last));
    fixUnderflow(page, last);
    return max;
}

/** @brief Si el hijo `i` quedó con menos claves que el mínimo: pedir prestado o fusionar. */
template <typename Traits, template <typename> typename... Mixins>
void BaseBTree<Traits, Mixins...>::fixUnderflow(Page* parent, size_t i) {
    Page* c = parent->child(i);
    if (!c->isUnderflow()) return;
    if (i > 0 && parent->child(i - 1)->size() > c->minKeys())
        parent->borrowFromLeft(i);
    else if (i < parent->size() && parent->child(i + 1)->size() > c->minKeys())
        parent->borrowFromRight(i);
    else
        parent->mergeChildren(i > 0 ? i - 1 : i);
}

// ------------------------------- Consultas ----------------------------------

template <typename Traits, template <typename> typename... Mixins>
auto BaseBTree<Traits, Mixins...>::find(const value_type& value) const -> const Node* {
    std::lock_guard lock(m_mutex);
    const Page* page = m_pRoot;
    while (page) {
        size_t i = page->findPlace(value, Compare());
        if (i < page->size() && equal(page->key(i).getValue(), value))
            return &page->key(i);
        page = page->child(i);
    }
    return nullptr;
}

template <typename Traits, template <typename> typename... Mixins>
size_t BaseBTree<Traits, Mixins...>::height() const {
    std::lock_guard lock(m_mutex);
    size_t h = 0;
    for (const Page* page = m_pRoot; page && !page->empty(); page = page->child(0))
        ++h;
    return h;
}

template <typename Traits, template <typename> typename... Mixins>
void BaseBTree<Traits, Mixins...>::rebuild() {
    std::lock_guard lock(m_mutex);
    Vector<VectorAscTraits<value_type>> tmp;
    for (const auto& node : *this)
        tmp.push_back(node.getValue(), node.getRef());
    clear();
    for (size_t i = 0; i < tmp.size(); ++i)
        push_back(tmp[i].getValue(), tmp[i].getRef());
}

// ------------------------------- Impresión ----------------------------------

template <typename Traits, template <typename> typename... Mixins>
std::ostream& BaseBTree<Traits, Mixins...>::print_tree(std::ostream& os) const {
    std::lock_guard lock(m_mutex);
    if (!m_pRoot || m_pRoot->empty()) return os << "(vacío)\n";
    printPage(os, m_pRoot, "", true, true);
    return os;
}

template <typename Traits, template <typename> typename... Mixins>
void BaseBTree<Traits, Mixins...>::printPage(std::ostream& os, const Page* page,
                                             const std::string& prefix, bool last, bool root) const {
    os << prefix << (root ? "" : (last ? "└── " : "├── ")) << "[";
    for (size_t i = 0; i < page->size(); ++i)
        os << (i ? " " : "") << page->key(i).getValue();
    os << "]\n";
    if (page->isLeaf()) return;
    std::string next = root ? "" : prefix + (last ? "    " : "│   ");
    for (size_t i = 0; i <= page->size(); ++i)
        printPage(os, page->child(i), next, i == page->size(), false);
}

#endif // __B_TREE_H__
