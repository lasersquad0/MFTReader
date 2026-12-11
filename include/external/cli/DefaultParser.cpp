//
// Project includes
//
#include "DefaultParser.h"

//
// Libs include
//

//
// STDLib/OS includes
//
#include <algorithm>
#include <cassert>


bool CDefaultParser::HandleToken(const cli_string &token)
{
    if (token == DASH || token == DDASH)
    {
        m_LastError = _U("No name specified for the option.");
        return false;
    }
    else if (token.compare(0, 2, DDASH) == 0)
    {
        if (m_CommandLine->HasOption(token.substr(2, token.size())))
        {
            m_LastError = _U("Duplicate option has been met: ") + token;
            return false;
        }

        if (!HandleLongOption(token))
        {
            m_LastError = _U("Unknown option has been met: ") + token;
            return false;
        }
    }
    else if (token.compare(0, 1, DASH) == 0)
    {
        if (m_CommandLine->HasOption(token.substr(1, token.size())))
        {
            m_LastError = _U("Duplicate option has been met: ") + token;
            return false;
        }

        if (!HandleShortOption(token))
        {
            m_LastError = _U("Unknown option has been met: ") + token;
            return false;
        }
    }
    else if (m_CurrentOption && m_CurrentOption->HasArgs())
    {
        if (m_CurrentOption->AcceptsArgs())
        {
            m_CurrentOption->AddArg(token);
            UpdateOptionsWithArguments(m_CurrentOption);
        }
        else
        {
            m_LastError = _U("Too many arguments for option: ") + m_CurrentOption->GetNonEmptyName(true);
            return false;
        }
    }
    else
    {
        m_LastError = _U("Unknown argument in command line: ") + token;
        return false;
        //TODO(Andrei): Handle unknown token
    }

    return true;
}

bool CDefaultParser::HandleLongOption(const cli_string &token)
{
    cli_string opt = token.substr(2, token.size());
    COption* longOption = m_OptionsList->GetOptionByLongName(opt);

    if (!longOption)
    {
        m_CurrentOption = nullptr;
        return false;
    }

    m_CurrentOption = longOption->HasArgs() ? longOption : nullptr;
    m_CommandLine->AddOption(longOption);
    UpdateRequiredOptions(longOption);
    return true;
}

bool CDefaultParser::HandleShortOption(const cli_string &token)
{
    cli_string opt = token.substr(1, token.size());
    COption* shortOption = m_OptionsList->GetOptionByShortName(opt);

    if (!shortOption)
    {
        m_CurrentOption = nullptr;
        return false;
    }

    m_CurrentOption = shortOption->HasArgs() ? shortOption : nullptr;
    m_CommandLine->AddOption(shortOption);
    UpdateRequiredOptions(shortOption);
    return true;
}

void CDefaultParser::UpdateOptionsWithArguments(COption *option)
{
    size_t neededArgs = option->GetNumRequiredArgs();
    size_t availableArgs = option->GetArgs().size();  // actual number of option arguments added at the current moment of time

    //bool argsAvailable = availableArgs >= neededArgs;// TODO shall we exit immediately if argsAvailable==false? no need doing 'for' in this case.

    if (availableArgs < neededArgs) return;

    cli_string shortName = option->GetShortName();
    cli_string longName = option->GetLongName();

    for (auto it = m_ExpectedOptionWithArguments.begin(); it != m_ExpectedOptionWithArguments.end(); ++it)
    {
        if( ((*it)->GetShortName() == shortName || ( !((*it)->GetLongName().empty()) && (*it)->GetLongName() == longName ) ) /* && argsAvailable */ )
        {
            m_ExpectedOptionWithArguments.erase(it);
            break;
        }
    }
}

void CDefaultParser::UpdateRequiredOptions(COption *option)
{
    cli_string shortName = option->GetShortName();
    cli_string longName = option->GetLongName();

    for (auto it = m_ExpectedOption.begin(); it != m_ExpectedOption.end(); ++it)
    {
        if ((*it)->GetShortName() == shortName || ( !((*it)->GetLongName().empty()) && (*it)->GetLongName() == longName ) )
        {
            m_ExpectedOption.erase(it);
            break;
        }
    }
}

bool CDefaultParser::CheckMissingRequiredArguments()
{
    for (auto it = m_ExpectedOptionWithArguments.begin(); it != m_ExpectedOptionWithArguments.end();)
    {
        if( //((*it)->GetNumRequiredArgs() == 0) || (*it)->GetArgs().empty()  && !(*it)->IsRequired() &&
            !m_CommandLine->HasOption((*it)->GetNonEmptyName()))
            it = m_ExpectedOptionWithArguments.erase(it);
        else
            ++it;
    }

    if (m_ExpectedOptionWithArguments.empty()) return false;

    m_LastError = _U("Missing arguments for option");
    m_LastError.append(m_ExpectedOptionWithArguments.size() == 1 ? _U("") : _U("s"));
    m_LastError.append(_U(": "));

    for (size_t i = 0; i < m_ExpectedOptionWithArguments.size(); ++i)
    {
        cli_string optName = m_ExpectedOptionWithArguments[i]->GetNonEmptyName(true);

        m_LastError.append(optName);
        if (i + 1 < m_ExpectedOptionWithArguments.size()) m_LastError.append(_U(", "));
    }

    return true;
}

//bool CDefaultParser::CheckMissingArguments()
//{
//    //if (!m_CommandLine->CheckMissingArguments()) return false;
//
//    vector_option_pt missing = m_CommandLine->GetOptionsWithMissingArguments();
//
//    if (missing.size() == 0) return false;
//
//    m_LastError = "Missing arguments for option";
//    m_LastError.append(missing.size() == 1 ? "" : "s");
//    m_LastError.append(": ");
//
//    for (size_t i = 0; i < missing.size(); ++i)
//    {
//        cli_string optName = missing[i]->GetNonEmptyName(true);
//
//        m_LastError.append(optName);
//        if (i + 1 < missing.size()) m_LastError.append(", ");
//    }
//
//    return true;
//}

// m_ExpectedOption should be empty after parsing command line
// if it is not empty that means error - not all required options are provided
bool CDefaultParser::CheckMissingRequiredOptions()
{
    if (m_ExpectedOption.empty()) return false;

    m_LastError = _U("Missing required option");
    m_LastError.append(m_ExpectedOption.size() == 1 ? _U("") : _U("s"));
    m_LastError.append(_U(": "));

    for (size_t i = 0; i < m_ExpectedOption.size(); ++i)
    {
        cli_string optName = m_ExpectedOption[i]->GetNonEmptyName(true);

        m_LastError.append(optName);
        if (i + 1 < m_ExpectedOption.size()) m_LastError.append(_U(", "));
    }

    return true;
}

bool CDefaultParser::CheckMutuallyExclusive()
{
    auto& optList = m_CommandLine->GetOptions();

    if (optList.empty()) return false;

    cli_string auxStr;
    std::set<cli_string> meSet; 

    for (auto opt: optList)
    {
        cli_string meList;

        auto& excl = opt->GetExcludes();
        for (const auto po : excl) // po is COption* type
        {
            auto iter = std::find_if(optList.begin(), optList.end(), [po](COption* a)->bool { return *po == *a;});
            if (iter != optList.end())
            {
                meSet.insert(DASH + opt->GetShortName());
                meSet.insert(DASH + (*iter)->GetShortName());
            }
        }
    }

    assert(meSet.size() != 1);
    if (meSet.size() == 0) return false;

    for (const auto& item : meSet)
    {
        if(auxStr.size() > 0) auxStr.append(_U(", "));
        auxStr.append(item);
    }

    m_LastError = _U("There are mutually exclusive options found: ") + auxStr;

    return true;
}

bool CDefaultParser::Parse(COptionsList* options, CCommandLine* cmd, cli_char* argv[], int argc)
{
    vector_string_t args;
    args.resize((size_t)(argc - 1), _U(""));

    for (int i = 1; i < argc; ++i) // i=1: bypass program name (argv[0])
    {
        args[i - 1] = argv[i];
    }

    return Parse(options, cmd, args);
}

bool CDefaultParser::Parse(COptionsList *options, CCommandLine *cmd, const vector_string_t& args)
{
    if (args.size() == 0)
    {
        m_LastError = _U("Empty list of options in command line");
        return false;
    }

    if (options == nullptr)
    {
        m_LastError = _U("COptionsList can not be nullptr");
        return false;
    }

    if (cmd == nullptr)
    {
        m_LastError = _U("CCommandLine can not be nullptr");
        return false;
    }

    m_OptionsList = options;
    m_CommandLine = cmd;

    m_ExpectedOption = options->GetRequiredOptions();
    m_ExpectedOptionWithArguments = options->GetOptionsWithRequiredArguments();

    for (const auto &arg : args)
    {
        if (arg.empty()) continue; // bypass empty options or arguments

        if (!HandleToken(arg))
        {
            m_CommandLine->Clear();
            return false;
        }
    }

    if (CheckMissingRequiredOptions() || CheckMissingRequiredArguments() || CheckMutuallyExclusive() /* || CheckMissingArguments()*/)
    {
        return false;
    }

    m_LastError.clear();
    return true;
}

