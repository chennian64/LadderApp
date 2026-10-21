using System.Collections.Generic;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

internal interface IHasExpression
{
	ICollection<string> DetermineExpressions();
}
