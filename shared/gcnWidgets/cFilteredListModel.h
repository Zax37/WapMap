#ifndef SHR_FILTEREDLISTMODEL_H
#define SHR_FILTEREDLISTMODEL_H

#include "guichan/listmodel.hpp"

namespace SHR {
class GCN_CORE_DECLSPEC FilteredListModel : public gcn::ListModel {
private:
    std::vector<std::string> vFiltered;
    std::vector<std::string> vFull;
    std::string strFilter;

public:
    FilteredListModel(gcn::ListModel *listModel);

    FilteredListModel(std::vector<std::string> &v);

    ~FilteredListModel() {}

    int getNumberOfElements() override { return vFiltered.size(); }

    std::string getElementAt(int i) override { return ( i < 0 || i >= vFiltered.size() ) ? std::string() : vFiltered[i]; }

    bool setFilter(std::string filter);

};

}

#endif