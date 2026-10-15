using _3S.CoDeSys.Core.Components;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{6297ED70-94AC-4533-A10A-4B71CE56D8CD}")]
public class PageOrientedCFCMethodEditorFactory : AbstractCFCMethodEditorFactory
{
	protected override bool PageOriented => true;
}
