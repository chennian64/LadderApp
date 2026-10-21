using _3S.CoDeSys.LanguageModelUtilities;
using _3S.CoDeSys.Refactoring;

namespace _3S.CoDeSys.AlarmConfigurationObjects.Refactoring;

internal interface ISupportsRefactoringRenameOperation
{
	bool Rename(IRefactoringRenameOperation renameOperation, ICrossReferenceNode node);

	bool Rename(IRefactoringRenameOperation renameOperation, ICrossReferenceNode node, byte byCol);
}
