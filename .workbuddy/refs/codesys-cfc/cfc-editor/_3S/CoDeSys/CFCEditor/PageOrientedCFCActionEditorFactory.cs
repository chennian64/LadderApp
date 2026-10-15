using _3S.CoDeSys.Core.Components;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{EB45B588-D018-4FDA-B7B2-61E052B31EAA}")]
public class PageOrientedCFCActionEditorFactory : AbstractCFCActionEditorFactory
{
	protected override bool PageOriented => true;
}
