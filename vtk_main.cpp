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

#include <string>
#include "containers/graphs/graph.h"
#include "utilities/vtk_graph.h"

using namespace std;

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
    DrawGraphVtk(peru, "Graph<string, int> (no dirigido)", folder.empty() ? "" : folder + "graph_string.png");

    Graph<GraphTraits<TX, TX>> numbers(true);
    numbers.addEdge(1, 2, 7);
    numbers.addEdge(1, 3, 9);
    numbers.addEdge(2, 4, 10);
    numbers.addEdge(3, 4, 2);
    numbers.addEdge(4, 1, 5);
    DrawGraphVtk(numbers, "Graph<int, int> (dirigido)", folder.empty() ? "" : folder + "graph_int.png");
    return 0;
}
