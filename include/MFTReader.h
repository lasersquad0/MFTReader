#pragma once


#define OPT_R U("r")   // "by Record ID"
#define OPT_P U("p")   // "by Path"
#define OPT_S U("s")   // "collect Statistic"
#define OPT_C U("c")   // "build Cache for file search"
#define OPT_T U("t")   // "Testing" - for testing purposes

void PrintUsage(COptionsList& options);
void DefineOptions(COptionsList& options);
void InitLogger();
