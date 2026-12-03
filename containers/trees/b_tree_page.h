/**
 * @file b_tree_page.h
 * @ingroup containers
 * @brief Página (nodo) del árbol B, su iterador in-order y los Traits del árbol.
 *
 * Aquí está la lógica LOCAL de un nodo: buscar posición, insertar/quitar claves,
 * dividir (split), pedir prestado (borrow) y fusionar (merge) hijos.
 * Esta capa no sabe nada de mutex, mixins ni contenedores: eso vive en `b_tree.h`.
 *
 * Reglas (ver `b_tree.h`): orden `m` = máximo `m` hijos (`m-1` claves); toda página
 * excepto la raíz tiene al menos `(m + 1) / 2 - 1` claves.
 */

#ifndef __B_TREE_PAGE_H__
#define __B_TREE_PAGE_H__
#include "../core/general_node.h"
#include "../core/general_iterator.h"
#include "../core/general_container.h"   // AscendingTraits, DescendingTraits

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
 * Cada página conoce a su padre (`m_parent`): así el iterador puede subir
 * sin usar una pila (igual que `BinaryTreeNode` en `binary_tree.h`).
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
    MySelf*  m_parent   = nullptr;  /**< Página padre (`nullptr` en la raíz). */

    /** @brief Coloca `page` como hijo `i` y le dice que esta página es su padre. */
    void link(size_t i, MySelf* page) {
        m_children[i] = page;
        if (page) page->m_parent = this;
    }

public:
    BTreePage(size_t order) : m_order(order) {
        m_keys     = new Node[m_order];
        m_children = new MySelf*[m_order + 1]();   // () -> todos en nullptr
    }
    // OJO: una página es dueña de sus hijos (los libera en el destructor).
    // No copiarla nunca por valor: se liberarían dos veces. Siempre se usa por puntero.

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

    /** @brief Mínimo de claves permitido en una página que no es raíz: (m + 1) / 2 - 1 (división entera). */
    size_t minKeys()    const { return (m_order + 1) / 2 - 1; }
    /** @brief Hay desborde cuando se llega a `m` claves (el máximo es `m-1`). */
    bool   isOverflow() const { return m_size >= m_order; }
    /** @brief Hay subdesborde cuando quedan menos claves que el mínimo. */
    bool   isUnderflow()const { return m_size < minKeys(); }

    Node&       key(size_t i)         { return m_keys[i]; }
    const Node& key(size_t i)   const { return m_keys[i]; }
    MySelf*     child(size_t i) const { return m_children[i]; }
    MySelf*     parent()        const { return m_parent; }
    void        setChild(size_t i, MySelf* page) { link(i, page); }
    void        setParent(MySelf* page)          { m_parent = page; }

    /** @brief Posición de `page` entre los hijos de esta página (`size()+1` si no es hijo). */
    size_t childIndex(const MySelf* page) const {
        for (size_t i = 0; i <= m_size; ++i)
            if (m_children[i] == page) return i;
        return m_size + 1;
    }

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
    void insert(size_t i, const Node& node, MySelf* rightChild = nullptr) {
        for (size_t j = m_size; j > i; --j)
            m_keys[j] = m_keys[j - 1];
        for (size_t j = m_size + 1; j > i + 1; --j)
            m_children[j] = m_children[j - 1];
        m_keys[i] = node;
        link(i + 1, rightChild);
        ++m_size;
    }

    /**
     * @brief Quita la clave `i` y el hijo a su derecha (`i+1`), desplazando a la izquierda.
     * @return La clave quitada. El hijo quitado NO se libera: queda a cargo de quien llama.
     */
    Node remove(size_t i) {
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
    void split(size_t i) {
        MySelf* left  = m_children[i];
        size_t  mid   = left->m_size / 2;
        MySelf* right = new MySelf(m_order);

        right->m_size = left->m_size - mid - 1;
        for (size_t j = 0; j < right->m_size; ++j)
            right->m_keys[j] = left->m_keys[mid + 1 + j];
        for (size_t j = 0; j <= right->m_size; ++j) {
            right->link(j, left->m_children[mid + 1 + j]);
            left->m_children[mid + 1 + j] = nullptr;
        }
        Node up = left->m_keys[mid];
        left->m_size = mid;
        insert(i, up, right);
    }

    /**
     * @brief El hijo `i` toma prestada una clave de su hermano izquierdo, pasando por el padre.
     *
     *   padre: [ ... P ... ]          padre: [ ... L2 ... ]
     *           /       \      ==>            /        \
     *    [L1 L2]        [C]            [L1]         [P C]
     */
    void borrowLeft(size_t i) {
        MySelf* c = m_children[i];
        MySelf* l = m_children[i - 1];
        // abrir hueco en la posición 0 de c
        for (size_t j = c->m_size; j > 0; --j)
            c->m_keys[j] = c->m_keys[j - 1];
        for (size_t j = c->m_size + 1; j > 0; --j)
            c->m_children[j] = c->m_children[j - 1];
        c->m_keys[0]     = m_keys[i - 1];
        c->link(0, l->m_children[l->m_size]);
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
    void borrowRight(size_t i) {
        MySelf* c = m_children[i];
        MySelf* r = m_children[i + 1];
        c->m_keys[c->m_size]         = m_keys[i];
        c->link(c->m_size + 1, r->m_children[0]);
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
    void merge(size_t i) {
        MySelf* l = m_children[i];
        MySelf* r = m_children[i + 1];

        l->m_keys[l->m_size] = m_keys[i];
        for (size_t j = 0; j < r->m_size; ++j)
            l->m_keys[l->m_size + 1 + j] = r->m_keys[j];
        for (size_t j = 0; j <= r->m_size; ++j) {
            l->link(l->m_size + 1 + j, r->m_children[j]);
            r->m_children[j] = nullptr;
        }
        l->m_size += 1 + r->m_size;
        r->m_size = 0;
        remove(i);      // quita la clave i y el puntero a r (hijo i+1)
        delete r;       // r ya no tiene hijos: se libera solo la página
    }
};

// ============================================================================
// 2. Iterador (in-order)
// ============================================================================

/**
 * @class BTreeIterator
 * @brief Recorre las claves del árbol B en orden ascendente según `Compare`.
 *
 * No usa estructuras adicionales: solo guarda la página actual y el índice de la
 * clave actual. Para avanzar baja por los hijos o sube por `parent()`.
 */
template <typename T>
class BTreeIterator : public GeneralIterator<BTreeIterator<T>, GeneralNode<T>> {
public:
    using Parent = GeneralIterator<BTreeIterator<T>, GeneralNode<T>>;
    using Page   = BTreePage<T>;
    using Parent::m_ptr;
private:
    Page*  m_page  = nullptr;   /**< Página de la clave actual. */
    size_t m_index = 0;         /**< Índice de la clave actual dentro de `m_page`. */

    /** @brief Baja desde `page` siempre por el hijo 0 hasta llegar a una hoja. */
    void goLeft(Page* page) {
        while (!page->isLeaf())
            page = page->child(0);
        m_page  = page;
        m_index = 0;
    }
    /** @brief Hace que `m_ptr` apunte a la clave actual (o `nullptr` si terminó). */
    void update() {
        m_ptr = m_page ? &m_page->key(m_index) : nullptr;
    }
public:
    /** @brief Construye un iterador al menor elemento de `root` (o `end()` si `root` es nulo/vacío). */
    BTreeIterator(Page* root = nullptr) : Parent(nullptr) {
        if (root && !root->empty()) goLeft(root);
        update();
    }

    /**
     * @brief Avanza a la siguiente clave en orden.
     *
     *  1. Página interna: lo siguiente es lo más a la izquierda del hijo `m_index + 1`.
     *  2. Hoja con más claves: la siguiente clave de la misma hoja.
     *  3. Hoja terminada: subir por `parent()` hasta llegar desde un hijo `i` que
     *     tenga clave `i` en el padre (esa es la siguiente). Si se llega a la raíz, fin.
     */
    BTreeIterator& operator++() {
        if (!m_page) return *this;

        if (!m_page->isLeaf()) {                          // caso 1
            goLeft(m_page->child(m_index + 1));
        } else if (m_index + 1 < m_page->size()) {        // caso 2
            ++m_index;
        } else {                                          // caso 3
            Page* page = m_page;
            m_page = nullptr;
            while (page->parent()) {
                Page*  up = page->parent();
                size_t i  = up->childIndex(page);
                if (i < up->size()) { m_page = up; m_index = i; break; }
                page = up;
            }
        }
        update();
        return *this;
    }
};

// ============================================================================
// 3. Traits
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

#endif // __B_TREE_PAGE_H__
