#include "Modules/ModuleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

// The engine treats the first bare word on the command line as a level to open.
// "--screenshot <file>" and "--self-test <file>" pass a bare file path, so before the
// engine starts we glue each value to its switch ("--screenshot=<file>"). That keeps
// the path out of the level slot, whatever form (relative or absolute) it takes.
// Names are compared as whole tokens, so "mode-test" never claims "--mode-test-shot".
class FPrismGameModule : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override
	{
		static const TCHAR* Switches[] = { TEXT("screenshot"), TEXT("self-test"), TEXT("help-page"), TEXT("card-tip"), TEXT("help-shots"), TEXT("puzzle-test"), TEXT("puzzle-test-shot"), TEXT("mode-test"), TEXT("trial"), TEXT("curio"), TEXT("vigil"), TEXT("respite-shot"),
			TEXT("mode-test-shot"), TEXT("level"), TEXT("boss"), TEXT("boss-shot"), TEXT("belt-shot"), TEXT("modes-shot"), TEXT("modes-tab"), TEXT("title-shot-720"), TEXT("confirm-shot") };

		TArray<FString> Tok;
		const TCHAR* Str = FCommandLine::Get();
		FString T;
		while (FParse::Token(Str, T, false)) Tok.Add(T);

		bool bChanged = false;
		FString Out;
		for (int32 i = 0; i < Tok.Num(); ++i)
		{
			FString A = Tok[i];
			FString Name = A;
			while (Name.StartsWith(TEXT("-"))) Name.RightChopInline(1);
			bool bSwitch = false;
			if (A.StartsWith(TEXT("-")))
				for (const TCHAR* S : Switches) bSwitch |= Name.Equals(S, ESearchCase::IgnoreCase);

			if (bSwitch && Tok.IsValidIndex(i + 1) && !Tok[i + 1].StartsWith(TEXT("-")))
			{
				A = FString::Printf(TEXT("--%s=\"%s\""), *Name.ToLower(), *Tok[i + 1].TrimQuotes());
				++i;
				bChanged = true;
			}
			else if (A.Contains(TEXT(" ")) && !A.StartsWith(TEXT("\"")))
			{
				A = FString::Printf(TEXT("\"%s\""), *A);
			}
			if (!Out.IsEmpty()) Out += TEXT(" ");
			Out += A;
		}
		if (bChanged) FCommandLine::Set(*Out);
	}
};

IMPLEMENT_PRIMARY_GAME_MODULE(FPrismGameModule, Game, "Game");
