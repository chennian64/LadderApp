using System;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{9A3AC02C-24AA-4a7b-9718-E8F20EDA26A0}")]
public class NWLCommandCategory : ICommandCategory
{
	public string Description => AdStrings.CommandCategoryDescription;

	public string Text => AdStrings.CommandCategoryName;

	public static Guid TypeGuid => ((TypeGuidAttribute)typeof(NWLCommandCategory).GetCustomAttributes(typeof(TypeGuidAttribute), inherit: false)[0]).Guid;
}
