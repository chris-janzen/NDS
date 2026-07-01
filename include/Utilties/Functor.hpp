#pragma once

#include <utility>

template<typename>
class BasicFunctor;

template<typename ReturnT, typename... TArgs>
class BasicFunctor<ReturnT(TArgs...)>
{
    using PtrToFunctionType = ReturnT (*)(TArgs...);

public:
    BasicFunctor() = delete;
    BasicFunctor(PtrToFunctionType functionPtr) : functionPtr_(functionPtr) {}

    ReturnT operator()(TArgs... params) { return (functionPtr_)(std::forward<TArgs>(params)...); }

private:
    PtrToFunctionType functionPtr_;
};

template<typename>
class MemberFunctor;

template<typename ReturnT, typename ObjT, typename... TArgs>
class MemberFunctor<ReturnT (ObjT::*)(TArgs...)>
{
    using PtrToMemberFunctionType = ReturnT (ObjT::*)(TArgs...);

public:
    MemberFunctor() = delete;

    MemberFunctor(PtrToMemberFunctionType memberFunctionPtr, ObjT& objectRef) :
        memberFunctionPtr_(memberFunctionPtr),
        objectPtr_(&objectRef)
    {
    }

    ReturnT operator()(TArgs... params) { return (objectPtr_->*memberFunctionPtr_)(std::forward<TArgs>(params)...); }

private:
    PtrToMemberFunctionType memberFunctionPtr_;
    ObjT* objectPtr_;
};
