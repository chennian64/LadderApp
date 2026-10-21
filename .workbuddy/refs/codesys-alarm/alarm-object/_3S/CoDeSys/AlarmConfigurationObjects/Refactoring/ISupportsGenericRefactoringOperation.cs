using System;
using _3S.CoDeSys.LanguageModelUtilities;
using _3S.CoDeSys.Refactoring;

namespace _3S.CoDeSys.AlarmConfigurationObjects.Refactoring;

internal interface ISupportsGenericRefactoringOperation
{
	bool Refactor(IRefactoringHelper3 refactoringHelper3, RefactoringExecutionPerformerEventArgs refactoringEvent, ICrossRefCollection crossReferences, Guid objectGuid, ICrossReferenceNode node);
}
