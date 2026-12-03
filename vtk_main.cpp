/**
 * @file vtk_main.cpp
 * @ingroup demos
 * @brief Visualización con VTK de los grafos del repo.
 *
 * Compilar: make vtk    Ejecutar: make vtk-run
 * Sin ventana: ./vtk_main --png carpeta   (guarda un PNG por grafo)
 */

#include <vtkAutoInit.h>
VTK_MODULE_INIT(vtkRenderingOpenGL2);
VTK_MODULE_INIT(vtkInteractionStyle);
VTK_MODULE_INIT(vtkRenderingFreeType);
VTK_MODULE_INIT(vtkRenderingContextOpenGL2);

#include <iostream>
#include <string>
#include "containers/graphs/graph.h"
#include "utilities/vtk_graph.h"

using namespace std;

TX Identidad(const TX& edge) { return edge; }
template <typename V>
TX SinHeuristica(const V&, const V&) { return 0; }

// Calcula el camino con A* (h = 0) e imprime su costo
template <typename Graph>
Vector<VectorAscTraits<typename Graph::Vertex>> Camino(const Graph& graph, const typename Graph::Vertex& from,
                                                      const typename Graph::Vertex& to) {
    Vector<VectorAscTraits<typename Graph::Vertex>> path;
    TX total = 0;
    if (graph.aStar(from, to, Identidad, SinHeuristica<typename Graph::Vertex>, path, total))
        cout << "Camino " << from << " -> " << to << ": costo " << total << "\n";
    return path;
}

int main(int argc, char** argv) {
    string folder = (argc > 2 && string(argv[1]) == "--png") ? string(argv[2]) + "/" : "";

    Graph<GraphTraits<string, TX>> peru;
    peru.addEdge("Lima", "Ica", 300);
    peru.addEdge("Lima", "Huancayo", 310);
    peru.addEdge("Ica", "Arequipa", 700);
    peru.addEdge("Huancayo", "Cusco", 600);
    peru.addEdge("Arequipa", "Cusco", 500);
    peru.addEdge("Arequipa", "Puno", 290);
    peru.addEdge("Cusco", "Puno", 390);
    peru.addVertex("San Martin");
    DrawGraphVtk(peru, "Graph<string, int>: Lima -> Puno", folder.empty() ? "" : folder + "graph_string.png",
                 Camino(peru, string("Lima"), string("Puno")));

    Graph<GraphTraits<TX, TX>> numbers(true);
    numbers.addEdge(1, 2, 7);
    numbers.addEdge(1, 3, 9);
    numbers.addEdge(2, 4, 10);
    numbers.addEdge(3, 4, 2);
    numbers.addEdge(4, 1, 5);
    DrawGraphVtk(numbers, "Graph<int, int>: 4 -> 3", folder.empty() ? "" : folder + "graph_int.png",
                 Camino(numbers, 4, 3));
    return 0;
}
