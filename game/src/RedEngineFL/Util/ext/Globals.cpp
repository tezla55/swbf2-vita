#include "Globals.h"

template bool util::BaseArray<util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >*,
    util::TypedArrayAllocator<util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >*, util::SingletonAllocator<util::DefaultStaticAllocator> > >::Reserve_(int, bool);

template bool util::BaseArray<float*,
    util::TypedArrayAllocator<float*, util::SingletonAllocator<util::DefaultStaticAllocator> > >::Reserve_(int, bool);

template bool util::BaseArray<bool*,
    util::TypedArrayAllocator<bool*, util::SingletonAllocator<util::DefaultStaticAllocator> > >::Reserve_(int, bool);

template bool util::Vector<util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >*, util::BaseArray<util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >*,
    util::TypedArrayAllocator<util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >*, util::SingletonAllocator<util::DefaultStaticAllocator> > > >::SetSize_(int, bool);

template unsigned int util::HashTable_<util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >*, char const*, util::HashTable<util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::ElemVecT, util::HashTable<util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::KeyVecT, util::HashTable<util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::HashVecT>::FindIndex_(unsigned int) const;
namespace util
{

util::Globals globals;
}

template util::HashTable_<util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >*, char const*, util::HashTable<util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::ElemVecT, util::HashTable<util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::KeyVecT, util::HashTable<util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::HashVecT>::HashTable_();

template util::HashTable_<int*, char const*, util::HashTable<int*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::ElemVecT, util::HashTable<int*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::KeyVecT, util::HashTable<int*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::HashVecT>::HashTable_();

template util::HashTable_<float*, char const*, util::HashTable<float*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::ElemVecT, util::HashTable<float*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::KeyVecT, util::HashTable<float*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::HashVecT>::HashTable_();

template util::HashTable_<bool*, char const*, util::HashTable<bool*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::ElemVecT, util::HashTable<bool*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::KeyVecT, util::HashTable<bool*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::HashVecT>::HashTable_();

util::Globals::Globals()
{
}

template util::HashTable<int*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::~HashTable();

template util::HashTable<float*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::~HashTable();

template util::HashTable<util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::~HashTable();

template util::HashTable_<int*, char const*, util::HashTable<int*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::ElemVecT, util::HashTable<int*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::KeyVecT, util::HashTable<int*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::HashVecT>::~HashTable_();

template util::HashTable_<float*, char const*, util::HashTable<float*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::ElemVecT, util::HashTable<float*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::KeyVecT, util::HashTable<float*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::HashVecT>::~HashTable_();

template util::HashTable_<util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >*, char const*, util::HashTable<util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::ElemVecT, util::HashTable<util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::KeyVecT, util::HashTable<util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::HashVecT>::~HashTable_();

util::Globals::~Globals()
{
    for (util::HashTable_<util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >*, char const*, util::HashTable<util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::ElemVecT, util::HashTable<util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::KeyVecT, util::HashTable<util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::HashVecT>::Itor it = vsetMap_.Begin(); it != vsetMap_.End(); ++it)
    {
        util::Buffer buf(*it, sizeof(util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >));
        util::SingletonAllocator<util::DefaultStaticAllocator>::Deallocate(buf);
    }
}

template util::BaseArray<float*,
    util::TypedArrayAllocator<float*, util::SingletonAllocator<util::DefaultStaticAllocator> > >::~BaseArray();

template util::BaseArray<util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >*,
    util::TypedArrayAllocator<util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >*, util::SingletonAllocator<util::DefaultStaticAllocator> > >::~BaseArray();

template util::BaseArray<bool*,
    util::TypedArrayAllocator<bool*, util::SingletonAllocator<util::DefaultStaticAllocator> > >::~BaseArray();

template void util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >::operator delete(void*, util::IAllocator&);

template util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >*& util::HashTable_<util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >*, char const*, util::HashTable<util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::ElemVecT, util::HashTable<util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::KeyVecT, util::HashTable<util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::HashVecT>::Get(char const* const&);

util::Globals& util::Globals::GetInstance()
{
    return util::globals;
}

util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >&
util::Globals::GetSet(const char* pcName)
{
    util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >*& rpSet = vsetMap_[pcName];
    if (!rpSet)
    {
        rpSet = new (DefaultStaticAllocator::GetInstance()) util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >;
    }
    return *rpSet;
}

template void util::HashTable<util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >*, char const*, util::SingletonAllocator<util::DefaultStaticAllocator> >::Reallocate(int);
