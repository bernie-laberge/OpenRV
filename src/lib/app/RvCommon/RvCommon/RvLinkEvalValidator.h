//
//  Copyright (c) 2026 Autodesk, Inc. All Rights Reserved.
//
//  SPDX-License-Identifier: Apache-2.0
//
#pragma once

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <string>
#include <string_view>

namespace Rv
{

    //
    //  Strict validation of the -eval / -pyeval expression carried by an rvlink:// URL.
    //
    //  rvlink URLs can come from any web page, so the expression must never be free-form code.
    //  Only the calls issued by the ShotGrid / Flow Production Tracking web integration are
    //  accepted. The expression must be a ';'-separated list of statements, each one being
    //  a call of the form:
    //
    //      <allowed receiver>.<allowed function>(<arguments>)
    //
    //  where <arguments> may only contain integers, whitespace, the punctuation ,{}[]() , the type
    //  names int and string, and double-quoted string literals made of a restricted character set.
    //  Anything else (other identifiers, operators, escapes, comments, ...) is rejected.
    //
    namespace RvLinkEvalValidator
    {
        //  Full "<receiver>.<function>" prefixes; the argument list must follow immediately.
        inline constexpr std::array<std::string_view, 5> kAllowedCalls = {
            "shotgun.theMode().setServerURLValue",
            "shotgun.sessionFromVersionIDs",
            "shotgun.compareFromVersionIDs",
            "shotgun_review_app.theMode().setServer",
            "shotgun_review_app.theMode().launchTimeline",
        };

        inline constexpr std::array<std::string_view, 2> kAllowedTypeNames = {"int", "string"};

        inline constexpr std::string_view kStatementSeparator = ";";
        inline constexpr std::string_view kAllowedArgumentPunctuation = ",{}[]()";
        inline constexpr std::string_view kAllowedStringPunctuation = " _.:/@%?=&+~-,";

        inline bool isAllowedStringCharacter(char character)
        {
            return std::isalnum(static_cast<unsigned char>(character)) != 0
                   || kAllowedStringPunctuation.find(character) != std::string_view::npos;
        }

        inline std::string_view trim(std::string_view text)
        {
            while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front())) != 0)
            {
                text.remove_prefix(1);
            }
            while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back())) != 0)
            {
                text.remove_suffix(1);
            }
            return text;
        }

        inline bool isAllowedTypeName(std::string_view word)
        {
            return std::any_of(kAllowedTypeNames.begin(), kAllowedTypeNames.end(),
                               [word](std::string_view typeName) { return word == typeName; });
        }

        inline bool isLetter(char character) { return std::isalpha(static_cast<unsigned char>(character)) != 0; }

        //  Skips a double-quoted literal starting at position; returns false if it is malformed.
        inline bool skipStringLiteral(std::string_view text, std::size_t& position)
        {
            ++position; // opening quote
            while (position < text.size() && text[position] != '"')
            {
                if (!isAllowedStringCharacter(text[position]))
                {
                    return false;
                }
                ++position;
            }
            if (position == text.size())
            {
                return false; // unterminated string literal
            }
            ++position; // closing quote
            return true;
        }

        //  Skips a run of letters starting at position; returns true only for an allowed type name.
        inline bool skipTypeName(std::string_view text, std::size_t& position)
        {
            const std::size_t wordStart = position;
            while (position < text.size() && isLetter(text[position]))
            {
                ++position;
            }
            return isAllowedTypeName(text.substr(wordStart, position - wordStart));
        }

        //  The text after a call's opening parenthesis: literals and punctuation only.
        inline bool isAllowedArguments(std::string_view arguments)
        {
            int parenthesisDepth = 1; // the call's own opening parenthesis was already consumed
            std::size_t position = 0;

            while (position < arguments.size())
            {
                const char character = arguments[position];
                bool isValid = true;

                if (character == '"')
                {
                    isValid = skipStringLiteral(arguments, position);
                }
                else if (isLetter(character))
                {
                    isValid = skipTypeName(arguments, position);
                }
                else if (std::isdigit(static_cast<unsigned char>(character)) != 0
                         || std::isspace(static_cast<unsigned char>(character)) != 0)
                {
                    ++position;
                }
                else if (kAllowedArgumentPunctuation.find(character) != std::string_view::npos)
                {
                    if (character == '(')
                    {
                        ++parenthesisDepth;
                    }
                    else if (character == ')')
                    {
                        --parenthesisDepth;
                    }
                    ++position;
                    //  The call was closed before the end of the text: trailing code follows.
                    isValid = parenthesisDepth != 0 || position == arguments.size();
                }
                else
                {
                    isValid = false;
                }

                if (!isValid)
                {
                    return false;
                }
            }

            return parenthesisDepth == 0;
        }

        inline bool isAllowedStatement(std::string_view statement)
        {
            statement = trim(statement);

            for (const std::string_view allowedCall : kAllowedCalls)
            {
                if (statement.substr(0, allowedCall.size()) != allowedCall)
                {
                    continue;
                }

                const std::string_view remainder = trim(statement.substr(allowedCall.size()));
                if (remainder.empty() || remainder.front() != '(')
                {
                    return false;
                }
                return isAllowedArguments(remainder.substr(1));
            }

            return false;
        }

    } // namespace RvLinkEvalValidator

    //  Returns true only if expression consists solely of allowed statements.
    inline bool isAllowedRvLinkEval(const std::string& expression)
    {
        std::string_view remaining = expression;
        bool foundStatement = false;

        while (!RvLinkEvalValidator::trim(remaining).empty())
        {
            const std::size_t separatorPosition = remaining.find(RvLinkEvalValidator::kStatementSeparator);
            const std::string_view statement = remaining.substr(0, separatorPosition);

            if (!RvLinkEvalValidator::isAllowedStatement(statement))
            {
                return false;
            }
            foundStatement = true;

            if (separatorPosition == std::string_view::npos)
            {
                break;
            }
            remaining.remove_prefix(separatorPosition + RvLinkEvalValidator::kStatementSeparator.size());
        }

        return foundStatement;
    }

} // namespace Rv
