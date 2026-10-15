using _3S.CoDeSys.Core.Components;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{60299B83-7588-460E-9029-2C0641B38F22}")]
public class PageOrientedCFCTransitionEditorFactory : AbstractCFCTransitionEditorFactory
{
	protected override bool PageOriented => true;
}
