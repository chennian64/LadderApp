using System;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{F5614D69-B692-4b91-BA8B-F64121DDA81C}")]
public class CFCCommandCategory : ICommandCategory
{
	public string Description => Strings.CFCCommandCategory_Description;

	public string Text => Strings.CFCCommandCategory_Name;

	public static Guid TypeGuid => ((TypeGuidAttribute)typeof(CFCCommandCategory).GetCustomAttributes(typeof(TypeGuidAttribute), inherit: false)[0]).Guid;
}
