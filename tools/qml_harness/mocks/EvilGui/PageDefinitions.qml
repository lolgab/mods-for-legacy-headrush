import QtQuick 2.2

// Stand-in for Evil's page enums (read as PageDefinitions.<Value>): distinct values are all the pages compare.
QtObject {
	enum AppearMethod { AppearMethod_None, AppearMethod_LeftToRight, AppearMethod_RightToLeft, AppearMethod_TopToBottom, AppearMethod_BottomToTop }
	enum ButtonPosition { ButtonPosition_Default, ButtonPosition_TextRelated }
	enum Page { Page_None, Page_BlockDetails, Page_HWAssignments, Page_Menu, Page_Setlists }
	enum PageButton { PageButton_Back, PageButton_Hamburger, PageButton_HW }
	enum PageMenuLocation { PageMenuLocation_BottomLeft, PageMenuLocation_BottomRight, PageMenuLocation_TopLeft, PageMenuLocation_TopRight }
}
