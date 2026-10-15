using System.Drawing;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Messages;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{C0026AF3-6438-41D4-9B57-52A98EC1A5C3}")]
public class CFCMessageCategory : IMessageCategory
{
	public static readonly IMessageCategory Singleton = (IMessageCategory)(object)new CFCMessageCategory();

	public Icon Icon => null;

	public string Text => Strings.MessageCategory_Name;
}
