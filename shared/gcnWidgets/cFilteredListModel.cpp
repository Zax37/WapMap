#include "cFilteredListModel.h"
#include <algorithm>

namespace SHR {

FilteredListModel::FilteredListModel(gcn::ListModel *listModel) {
    for (int i = 0; i < listModel->getNumberOfElements(); i++)
        vFull.push_back(listModel->getElementAt(i));
    strFilter = "\0";
    vFiltered = vFull;
}

FilteredListModel::FilteredListModel(std::vector<std::string> &v) {
    vFull = v;
    vFiltered = vFull;
    strFilter = "\0";
}

bool FilteredListModel::setFilter(std::string filter) {
    if (strFilter.compare(filter) == 0) return 0;
    strFilter = filter;
    if (strFilter.length() == 0) {
        vFiltered = vFull;
        return 1;
    }
    for (const auto &str : vFull) {
        if (str.compare(strFilter) == 0) {
            vFiltered = vFull;
            return 1;
        }
    }
    std::transform(strFilter.begin(), strFilter.end(), strFilter.begin(), ::tolower);
    vFiltered.clear();
    for (const auto &str : vFull) {
        std::string strl = str;
        std::transform(strl.begin(), strl.end(), strl.begin(), ::tolower);
        if (strl.find(strFilter) != std::string::npos)
            vFiltered.emplace_back(str);
    }
    return 1;
}

}