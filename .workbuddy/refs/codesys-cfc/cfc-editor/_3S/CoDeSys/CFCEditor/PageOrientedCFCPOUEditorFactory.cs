using _3S.CoDeSys.Core.Components;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{71A7DCFE-D44F-44AF-82AB-495CFA7E3845}")]
public class PageOrientedCFCPOUEditorFactory : AbstractCFCPOUEditorFactory
{
	protected override bool PageOriented => true;
}
