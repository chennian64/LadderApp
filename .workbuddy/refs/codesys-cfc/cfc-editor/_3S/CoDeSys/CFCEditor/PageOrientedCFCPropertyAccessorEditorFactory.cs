using _3S.CoDeSys.Core.Components;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{F74C947A-FA94-4CCB-963B-AF9F42049633}")]
public class PageOrientedCFCPropertyAccessorEditorFactory : AbstractCFCPropertyAccessorEditorFactory
{
	protected override bool PageOriented => true;
}
