using System;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;

namespace _3S.CoDeSys.SFCEditor;

[TypeGuid("{9E811437-F3BD-4e49-B879-480F1DFBDF81}")]
public class SFCCommandCategory : ICommandCategory
{
	public string Description => Strings.GetString("SFCCommandCategory.Description");

	public string Text => Strings.GetString("SFCCommandCategory.Name");

	public static Guid TypeGuid => ((TypeGuidAttribute)typeof(SFCCommandCategory).GetCustomAttributes(typeof(TypeGuidAttribute), inherit: false)[0]).Guid;
}
